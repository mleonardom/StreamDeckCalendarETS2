using System.Buffers.Binary;
using System.Collections.Concurrent;
using System.IO;
using System.IO.Hashing;
using System.Text;
using HidSharp;

namespace StreamDeckApp.Protocol;

/// <summary>
/// Una conexión abierta con el HID vendor de la placa. Un hilo lee todas las tramas: los avisos
/// (0xA0/0xA1) salen por <see cref="EventReceived"/> y lo demás va a la orden en curso.
/// Las órdenes van de una en una (el protocolo lo exige); <see cref="Request"/> ya lo garantiza.
/// </summary>
public sealed class DeckDevice : IDisposable
{
    readonly HidStream _stream;
    readonly Thread _reader;
    readonly BlockingCollection<Frame> _responses = new();
    readonly object _requestLock = new();
    readonly byte[] _out = new byte[Proto.FrameSize + 1];
    byte _seq;
    volatile bool _disposed;
    int _disposeOnce;

    /// <summary>Aviso de tecla o encoder. Se dispara en el hilo lector: no bloquearlo.</summary>
    public event Action<DeckEvent>? EventReceived;

    /// <summary>La conexión se cerró (placa desconectada o reiniciada, o Dispose).</summary>
    public event Action? Closed;

    public bool IsOpen => !_disposed;

    DeckDevice(HidStream stream)
    {
        _stream = stream;
        _stream.ReadTimeout = Timeout.Infinite;
        _stream.WriteTimeout = 2000;
        _reader = new Thread(ReadLoop) { IsBackground = true, Name = "DeckDevice lector" };
        _reader.Start();
    }

    // ------------------------------------------------------------------ búsqueda

    /// <summary>Busca la colección HID vendor (página de uso 0xFF00) de la placa.</summary>
    public static HidDevice? Find()
    {
        foreach (var d in DeviceList.Local.GetHidDevices(Proto.Vid, Proto.Pid))
            if (IsVendorCollection(d))
                return d;
        return null;
    }

    static bool IsVendorCollection(HidDevice d)
    {
        try
        {
            foreach (var item in d.GetReportDescriptor().DeviceItems)
                foreach (var usage in item.Usages.GetAllValues())
                    if ((usage >> 16) == Proto.UsagePage)
                        return true;
            return false;
        }
        catch
        {
            // Si no se puede leer el descriptor: el vendor es la única colección de 64 bytes.
            try { return d.GetMaxInputReportLength() == 64 && d.GetMaxOutputReportLength() == 64; }
            catch { return false; }
        }
    }

    public static DeckDevice? TryOpen(HidDevice device)
        => device.TryOpen(out HidStream stream) ? new DeckDevice(stream) : null;

    // ------------------------------------------------------------------ tramas

    void ReadLoop()
    {
        var buf = new byte[Math.Max(64, SafeMaxInput())];
        try
        {
            while (!_disposed)
            {
                int n = _stream.Read(buf, 0, buf.Length);
                if (n <= 0) continue;
                // Windows devuelve el ID de informe delante.
                int off = (n == Proto.FrameSize + 1 && buf[0] == Proto.ReportId) ? 1 : 0;
                if (n - off < 3) continue;
                byte cmd = buf[off], seq = buf[off + 1];
                int len = Math.Min((int)buf[off + 2], Math.Min(Proto.Payload, n - off - 3));
                var data = buf.AsSpan(off + 3, len).ToArray();

                if (cmd is Proto.EventKey or Proto.EventEncoder)
                {
                    if (data.Length >= 4) RaiseEvent(cmd, data);
                }
                else
                {
                    _responses.Add(new Frame(cmd, seq, data));
                }
            }
        }
        catch
        {
            // Error de E/S: la placa se ha ido (reinicio, grabación, cable).
        }
        finally
        {
            Dispose();
        }
    }

    int SafeMaxInput()
    {
        try { return _stream.Device.GetMaxInputReportLength(); } catch { return 64; }
    }

    void RaiseEvent(byte cmd, byte[] d)
    {
        var ev = cmd == Proto.EventKey
            ? new DeckEvent(DeckEventKind.Key, d[0], d[1], 0, d[2], d[3] != 0)
            : new DeckEvent(DeckEventKind.Encoder, d[0], d[1], d[2], d[3], false);
        try { EventReceived?.Invoke(ev); } catch { /* que un manejador no tumbe el lector */ }
    }

    byte Send(byte cmd, ReadOnlySpan<byte> payload)
    {
        if (payload.Length > Proto.Payload) throw new ArgumentException("datos de más de 60 bytes");
        _seq = (byte)(_seq + 1);
        if (_seq == 0) _seq = 1;   // la secuencia 0 es la de los avisos
        Array.Clear(_out);
        _out[0] = Proto.ReportId;
        _out[1] = cmd;
        _out[2] = _seq;
        _out[3] = (byte)payload.Length;
        payload.CopyTo(_out.AsSpan(4));
        _stream.Write(_out);
        return _seq;
    }

    /// <summary>
    /// Manda una orden y espera su ACK (o HELLO_REPLY). Devuelve los datos extra del ACK y las tramas
    /// intermedias de esa misma orden (0x94, 0x95). <paramref name="timeoutMs"/> es de inactividad: cada
    /// trama recibida lo renueva.
    /// </summary>
    public (byte[] Extra, List<Frame> Frames) Request(byte cmd, ReadOnlySpan<byte> payload = default, int timeoutMs = 3000)
    {
        lock (_requestLock)
        {
            ObjectDisposedException.ThrowIf(_disposed, this);
            while (_responses.TryTake(out _)) { }   // restos de una orden anterior
            byte seq;
            try { seq = Send(cmd, payload); }
            catch (Exception e) when (e is IOException or TimeoutException or ObjectDisposedException)
            {
                Dispose();
                throw new DeckException($"orden 0x{cmd:X2}: no se pudo enviar ({e.Message})");
            }

            var frames = new List<Frame>();
            while (true)
            {
                Frame? f;
                try
                {
                    if (!_responses.TryTake(out f, timeoutMs))
                        throw new DeckException(_disposed ? "placa desconectada" : $"orden 0x{cmd:X2}: sin respuesta");
                }
                catch (InvalidOperationException) { throw new DeckException("placa desconectada"); }

                if (f.Seq != seq) continue;
                if (f.Cmd == Proto.Ack)
                {
                    if (f.Data.Length < 2 || f.Data[0] != cmd) continue;
                    byte status = f.Data[1];
                    if (status != 0)
                    {
                        var msg = CString(f.Data.AsSpan(2));
                        throw new DeckException($"{Proto.StatusText(status)}{(msg.Length > 0 ? ": " + msg : "")}", status);
                    }
                    return (f.Data[2..], frames);
                }
                if (f.Cmd == Proto.HelloReply && cmd == Proto.Hello)
                    return (f.Data, frames);
                frames.Add(f);
            }
        }
    }

    // ------------------------------------------------------------------ órdenes

    public DeckInfo Hello()
    {
        var (d, _) = Request(Proto.Hello);
        if (d.Length < 14) throw new DeckException("HELLO: respuesta demasiado corta");
        return new DeckInfo(
            Name: CString(d.AsSpan(14)),
            Protocol: d[0], Columns: d[1], Rows: d[2], IconSize: d[3], Pages: d[4], FromFile: d[5] != 0,
            FsTotal: BinaryPrimitives.ReadUInt32LittleEndian(d.AsSpan(6)),
            FsUsed: BinaryPrimitives.ReadUInt32LittleEndian(d.AsSpan(10)));
    }

    public void PutFile(string path, byte[] blob, IProgress<double>? progress = null)
    {
        var begin = new byte[8 + Encoding.UTF8.GetByteCount(path) + 1];
        BinaryPrimitives.WriteUInt32LittleEndian(begin, (uint)blob.Length);
        BinaryPrimitives.WriteUInt32LittleEndian(begin.AsSpan(4), Crc32.HashToUInt32(blob));
        Encoding.UTF8.GetBytes(path, begin.AsSpan(8));
        Request(Proto.FileBegin, begin);

        var chunk = new byte[Proto.Payload];
        for (int off = 0; off < blob.Length; off += Proto.DataChunk)
        {
            int n = Math.Min(Proto.DataChunk, blob.Length - off);
            BinaryPrimitives.WriteUInt32LittleEndian(chunk, (uint)off);
            blob.AsSpan(off, n).CopyTo(chunk.AsSpan(4));
            Request(Proto.FileData, chunk.AsSpan(0, 4 + n));
            progress?.Report((double)(off + n) / blob.Length);
        }
        Request(Proto.FileEnd);
    }

    public byte[] GetFile(string path)
    {
        var (extra, frames) = Request(Proto.FileRead, PathBytes(path));
        if (extra.Length < 8) throw new DeckException("lectura: ACK sin tamaño ni CRC");
        uint size = BinaryPrimitives.ReadUInt32LittleEndian(extra);
        uint crc = BinaryPrimitives.ReadUInt32LittleEndian(extra.AsSpan(4));
        using var ms = new MemoryStream();
        foreach (var f in frames)
        {
            if (f.Cmd != Proto.ReadData || f.Data.Length < 4) continue;
            if (BinaryPrimitives.ReadUInt32LittleEndian(f.Data) != ms.Length)
                throw new DeckException("lectura: trozo fuera de orden");
            ms.Write(f.Data, 4, f.Data.Length - 4);
        }
        var bytes = ms.ToArray();
        if (bytes.Length != size || Crc32.HashToUInt32(bytes) != crc)
            throw new DeckException("lectura: el CRC o el tamaño no coinciden");
        return bytes;
    }

    /// <summary>Lista una carpeta. Size es null en las subcarpetas.</summary>
    public List<(string Name, uint? Size)> List(string dir)
    {
        var (_, frames) = Request(Proto.FileList, PathBytes(dir));
        var list = new List<(string, uint?)>();
        foreach (var f in frames)
        {
            if (f.Cmd != Proto.ListEntry || f.Data.Length < 5) continue;
            uint size = BinaryPrimitives.ReadUInt32LittleEndian(f.Data);
            list.Add((CString(f.Data.AsSpan(4)), size == 0xFFFFFFFF ? null : size));
        }
        return list;
    }

    public void Delete(string path) => Request(Proto.FileDelete, PathBytes(path));

    /// <summary>Aplica /deck.json. Si no es válido lanza DeckException con el motivo y la placa sigue con la anterior.</summary>
    public void Reload() => Request(Proto.Reload, default, 5000);

    // ------------------------------------------------------------------ utilidades

    static byte[] PathBytes(string path)
    {
        var b = new byte[Encoding.UTF8.GetByteCount(path) + 1];
        Encoding.UTF8.GetBytes(path, b);
        return b;
    }

    static string CString(ReadOnlySpan<byte> s)
    {
        int z = s.IndexOf((byte)0);
        return Encoding.UTF8.GetString(z < 0 ? s : s[..z]);
    }

    public void Dispose()
    {
        if (Interlocked.Exchange(ref _disposeOnce, 1) != 0) return;
        _disposed = true;
        try { _stream.Dispose(); } catch { }
        _responses.CompleteAdding();
        try { Closed?.Invoke(); } catch { }
    }
}
