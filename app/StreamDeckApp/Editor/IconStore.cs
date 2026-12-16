using System.Collections.ObjectModel;
using System.Windows.Media;
using StreamDeckApp.Protocol;

namespace StreamDeckApp.Editor;

/// <summary>
/// Los iconos del editor: los que ya están en la placa (se descargan al abrir) y los importados, que se
/// suben al guardar. Se usa desde el hilo de la UI, salvo <see cref="DownloadAll"/>.
/// </summary>
public sealed class IconStore
{
    readonly Dictionary<string, byte[]> _blobs = new();
    readonly Dictionary<string, ImageSource> _images = new();
    readonly HashSet<string> _onBoard = new();
    readonly HashSet<string> _pending = new();   // importados o cambiados, por subir

    /// <summary>Nombres ordenados, para el desplegable de iconos.</summary>
    public ObservableCollection<string> Names { get; } = [];

    public ImageSource? Image(string name) => _images.GetValueOrDefault(name);
    public bool Exists(string name) => _blobs.ContainsKey(name);
    public int PendingCount => _pending.Count;

    /// <summary>Descarga todos los iconos de la placa. Bloquea: llamar dentro de DeckLink.Run en otro hilo.</summary>
    public static Dictionary<string, byte[]> DownloadAll(DeckDevice dev, IProgress<string>? progress)
    {
        var result = new Dictionary<string, byte[]>();
        var list = dev.List("/icons").Where(e => e.Size == IconImaging.BlobBytes && e.Name.EndsWith(".bin")).ToList();
        for (int i = 0; i < list.Count; i++)
        {
            var name = list[i].Name[..^4];
            progress?.Report($"Leyendo iconos de la placa ({i + 1}/{list.Count})…");
            result[name] = dev.GetFile($"/icons/{name}.bin");
        }
        return result;
    }

    public void SetFromBoard(Dictionary<string, byte[]> icons)
    {
        _blobs.Clear(); _images.Clear(); _onBoard.Clear(); _pending.Clear(); Names.Clear();
        foreach (var (name, blob) in icons)
        {
            Put(name, blob);
            _onBoard.Add(name);
        }
    }

    void Put(string name, byte[] blob)
    {
        _blobs[name] = blob;
        _images[name] = IconImaging.FromBlob(blob);
        if (!Names.Contains(name))
        {
            int i = 0;
            while (i < Names.Count && string.CompareOrdinal(Names[i], name) < 0) i++;
            Names.Insert(i, name);
        }
    }

    /// <summary>Añade o sustituye un icono; se subirá al guardar.</summary>
    public void Add(string name, byte[] blob)
    {
        Put(name, blob);
        _pending.Add(name);
    }

    /// <summary>Nombre de un icono idéntico ya presente (para no duplicar al importar lo mismo dos veces).</summary>
    public string? FindSame(byte[] blob) =>
        _blobs.FirstOrDefault(kv => kv.Value.AsSpan().SequenceEqual(blob)).Key;

    /// <summary>Un nombre libre a partir de otro: «notepad», «notepad_2»…</summary>
    public string FreeName(string wanted)
    {
        var baseName = IconImaging.SanitizeName(wanted);
        if (!Exists(baseName)) return baseName;
        for (int n = 2; ; n++)
        {
            var suffix = "_" + n;
            var cand = (baseName.Length + suffix.Length > 20 ? baseName[..(20 - suffix.Length)] : baseName) + suffix;
            if (!Exists(cand)) return cand;
        }
    }

    /// <summary>Iconos usados que hay que subir: los importados y los que no estaban en la placa.</summary>
    public List<(string Name, byte[] Blob)> ToUpload(IEnumerable<string> used) =>
        used.Where(n => _blobs.ContainsKey(n) && (_pending.Contains(n) || !_onBoard.Contains(n)))
            .Select(n => (n, _blobs[n])).ToList();

    /// <summary>Iconos de la placa que ya no usa ninguna tecla.</summary>
    public List<string> Orphans(IEnumerable<string> used)
    {
        var u = used.ToHashSet();
        return _onBoard.Where(n => !u.Contains(n)).ToList();
    }

    public void MarkUploaded(string name)
    {
        _pending.Remove(name);
        _onBoard.Add(name);
    }

    public void MarkDeleted(string name)
    {
        _onBoard.Remove(name);
        if (_pending.Contains(name)) return;   // importado y sin usar: se queda en el editor
        _blobs.Remove(name);
        _images.Remove(name);
        Names.Remove(name);
    }
}
