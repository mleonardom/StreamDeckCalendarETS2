using System.Text;
using System.Text.Json.Nodes;
using HidSharp;

namespace StreamDeckApp.Protocol;

/// <summary>
/// Mantiene la conexión con la placa: la busca, se reconecta sola cuando se reinicia, manda HELLO cada
/// 2 s y guarda una copia de /deck.json para saber qué hacer con los avisos de teclas.
/// </summary>
public sealed class DeckLink : IDisposable
{
    const int HelloPeriodMs = 2000;
    const int MaxHelloFailures = 3;

    readonly SemaphoreSlim _op = new(1, 1);          // una operación (o un HELLO) cada vez
    readonly AutoResetEvent _wake = new(false);
    readonly Thread _thread;
    volatile bool _stop;
    volatile DeckDevice? _dev;

    public DeckInfo? Info { get; private set; }

    /// <summary>Copia de /deck.json de la placa; null si usa la embebida o no se pudo leer.</summary>
    public JsonNode? Config { get; private set; }

    /// <summary>Texto de /deck.json tal como está en la placa (para el editor y para guardarlo).</summary>
    public string? ConfigText { get; private set; }

    public bool IsConnected => _dev is { IsOpen: true } && Info is not null;

    /// <summary>Cambió la conexión, la información de HELLO o la copia de la configuración.</summary>
    public event Action? StateChanged;

    /// <summary>Aviso de tecla o encoder (en el hilo lector).</summary>
    public event Action<DeckEvent>? DeckEvent;

    public event Action<string>? Log;

    public DeckLink()
    {
        DeviceList.Local.Changed += OnDevicesChanged;
        _thread = new Thread(Loop) { IsBackground = true, Name = "DeckLink" };
        _thread.Start();
    }

    void OnDevicesChanged(object? sender, DeviceListChangedEventArgs e)
    {
        // Solo interesa mientras se busca la placa; conectados, el cierre lo avisa el lector.
        if (_dev is null) _wake.Set();
    }

    void Loop()
    {
        bool reportedMissing = false;
        while (!_stop)
        {
            HidDevice? hid = null;
            try { hid = DeckDevice.Find(); } catch { }
            if (hid is null)
            {
                if (!reportedMissing) Write("Buscando la placa (VID 303A, PID 1001)…");
                reportedMissing = true;
                _wake.WaitOne(3000);
                continue;
            }

            var dev = DeckDevice.TryOpen(hid);
            if (dev is null)
            {
                Write("La placa está, pero no se pudo abrir su canal HID. Reintentando…");
                _wake.WaitOne(2000);
                continue;
            }
            reportedMissing = false;
            dev.Closed += () => _wake.Set();
            dev.EventReceived += ev => DeckEvent?.Invoke(ev);

            try
            {
                Session(dev);
            }
            catch (DeckException e)
            {
                Write($"Error de comunicación: {e.Message}");
            }
            finally
            {
                dev.Dispose();
                bool was = Info is not null;
                _dev = null;
                Info = null;
                if (was)
                {
                    Write("Placa desconectada.");
                    StateChanged?.Invoke();
                }
            }
            // Tras un reinicio la placa tarda en volver a enumerarse.
            if (!_stop) _wake.WaitOne(1000);
        }
    }

    void Session(DeckDevice dev)
    {
        _op.Wait();
        try
        {
            var info = dev.Hello();
            if (info.Protocol != Proto.Version)
                Write($"Aviso: la placa habla el protocolo {info.Protocol} y esta app el {Proto.Version}.");
            _dev = dev;
            Info = info;
            Write($"Conectada: {info.Name}, {info.Pages} página(s), configuración {(info.FromFile ? "de /deck.json" : "embebida")}.");
            LoadConfig(dev, info);
        }
        finally { _op.Release(); }
        StateChanged?.Invoke();

        int failures = 0;
        while (!_stop && dev.IsOpen)
        {
            _wake.WaitOne(HelloPeriodMs);
            if (_stop || !dev.IsOpen) break;
            if (!_op.Wait(0)) continue;   // hay una operación en marcha: ya cuenta como tráfico
            try
            {
                var info = dev.Hello();
                failures = 0;
                var old = Info;
                Info = info;
                // Otra herramienta (deckctl) cambió la configuración: releer la copia.
                if (old is null || old.Pages != info.Pages || old.FromFile != info.FromFile)
                {
                    LoadConfig(dev, info);
                    StateChanged?.Invoke();
                }
                else if (old != info)
                {
                    StateChanged?.Invoke();
                }
            }
            catch (DeckException e)
            {
                if (!dev.IsOpen) break;
                if (++failures >= MaxHelloFailures)
                {
                    Write($"La placa no responde ({e.Message}). Reconectando…");
                    break;
                }
            }
            finally { _op.Release(); }
        }
    }

    void LoadConfig(DeckDevice dev, DeckInfo info)
    {
        if (!info.FromFile)
        {
            Config = null;
            ConfigText = null;
            Write("La placa usa la configuración embebida (sin acciones launch/text).");
            return;
        }
        try
        {
            var text = Encoding.UTF8.GetString(dev.GetFile("/deck.json"));
            Config = JsonNode.Parse(text);
            ConfigText = text;
            Write($"Leída /deck.json de la placa ({text.Length} bytes).");
        }
        catch (Exception e) when (e is DeckException or System.Text.Json.JsonException)
        {
            Config = null;
            ConfigText = null;
            Write($"No se pudo leer /deck.json: {e.Message}. Las teclas launch/text no harán nada.");
        }
    }

    /// <summary>Releer /deck.json de la placa (p. ej. tras cambiarla con otra herramienta).</summary>
    public void RefreshConfig() => Run(dev =>
    {
        var info = dev.Hello();
        Info = info;
        LoadConfig(dev, info);
        StateChanged?.Invoke();
        return true;
    });

    /// <summary>El editor guardó una configuración nueva en la placa: actualizar la copia sin releerla.</summary>
    public void SetConfigText(string text)
    {
        Config = JsonNode.Parse(text);
        ConfigText = text;
        StateChanged?.Invoke();
    }

    /// <summary>Ejecuta una operación con la placa en exclusiva (sin HELLO por medio). Bloquea: llamar fuera del hilo de la UI.</summary>
    public T Run<T>(Func<DeckDevice, T> operation)
    {
        _op.Wait();
        try
        {
            var dev = _dev;
            if (dev is not { IsOpen: true }) throw new DeckException("la placa no está conectada");
            return operation(dev);
        }
        finally { _op.Release(); }
    }

    void Write(string line) => Log?.Invoke(line);

    public void Dispose()
    {
        _stop = true;
        DeviceList.Local.Changed -= OnDevicesChanged;
        _wake.Set();
        _dev?.Dispose();
        _thread.Join(2000);
    }
}
