using System.ComponentModel;
using System.Windows.Media;

namespace StreamDeckApp.Editor;

/// <summary>Una app de shell:AppsFolder (la lista «Todas las aplicaciones» del menú Inicio).</summary>
public sealed class AppEntry(string name, string appId) : INotifyPropertyChanged
{
    public string Name { get; } = name;
    public string AppId { get; } = appId;

    /// <summary>Elemento del shell: sirve para sacar el icono de cualquier tipo de app.</summary>
    public string ShellPath => @"shell:AppsFolder\" + AppId;

    /// <summary>
    /// Lo que abre la tecla. Las URL (juegos de Steam, webs) van tal cual; el resto por shell:AppsFolder,
    /// que vale igual para apps de la Store, programas clásicos y accesos de Office, y no depende de
    /// ningún acceso directo.
    /// </summary>
    public string LaunchPath => AppId.Contains("://") ? AppId : ShellPath;

    ImageSource? _icon;
    public ImageSource? Icon
    {
        get => _icon;
        set { _icon = value; PropertyChanged?.Invoke(this, new(nameof(Icon))); }
    }

    public bool IconLoaded { get; set; }

    public event PropertyChangedEventHandler? PropertyChanged;
}

public static class AppCatalog
{
    /// <summary>Las apps instaladas, por nombre. Lo mismo que lista Get-StartApps. Hilo STA.</summary>
    public static List<AppEntry> Load()
    {
        var list = new List<AppEntry>();
        var type = Type.GetTypeFromProgID("Shell.Application") ?? throw new InvalidOperationException("Sin Shell.Application");
        dynamic shell = Activator.CreateInstance(type)!;
        dynamic folder = shell.NameSpace("shell:AppsFolder");
        foreach (dynamic item in folder.Items())
        {
            string name = item.Name ?? "";
            string id = item.Path ?? "";
            if (name.Length > 0 && id.Length > 0) list.Add(new AppEntry(name, id));
        }
        list.Sort((a, b) => string.Compare(a.Name, b.Name, StringComparison.CurrentCultureIgnoreCase));
        return list;
    }
}
