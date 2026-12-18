using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace StreamDeckApp.Editor;

/// <summary>
/// Lee a qué apunta un acceso directo, para que la tecla guarde el destino y no el acceso: si se
/// guardara el .lnk y luego se borrara del escritorio, la tecla dejaría de abrir nada.
/// </summary>
public static class Shortcuts
{
    public sealed record Target(string Path, string Args);

    /// <summary>
    /// Destino de un .lnk (programa + argumentos) o de un .url (la URL: los juegos de Steam del
    /// escritorio son .url). Null si no es un acceso directo o si su destino no es un archivo normal:
    /// apps de la Store y accesos «anunciados» de algunos instaladores (Office). Esos hay que
    /// guardarlos tal cual, o elegirlos con «Elegir app…».
    /// </summary>
    public static Target? Resolve(string path)
    {
        try
        {
            return Path.GetExtension(path).ToLowerInvariant() switch
            {
                ".lnk" => ResolveLnk(path),
                ".url" => ResolveUrl(path),
                _ => null,
            };
        }
        catch
        {
            return null;
        }
    }

    public static bool IsShortcut(string path) =>
        Path.GetExtension(path).ToLowerInvariant() is ".lnk" or ".url";

    static Target? ResolveUrl(string path)
    {
        foreach (var line in File.ReadLines(path))
            if (line.StartsWith("URL=", StringComparison.OrdinalIgnoreCase))
            {
                var url = line[4..].Trim();
                return url.Length > 0 ? new Target(url, "") : null;
            }
        return null;
    }

    static Target? ResolveLnk(string path)
    {
        var link = (IShellLinkW)new ShellLink();
        try
        {
            ((IPersistFile)link).Load(path, 0);
            var sb = new StringBuilder(1024);
            link.GetPath(sb, sb.Capacity, IntPtr.Zero, SlgpRawPath);
            var target = Environment.ExpandEnvironmentVariables(sb.ToString());
            if (target.Length == 0 || !(File.Exists(target) || Directory.Exists(target))) return null;
            sb.Clear();
            link.GetArguments(sb, sb.Capacity);
            return new Target(target, sb.ToString());
        }
        finally { Marshal.ReleaseComObject(link); }
    }

    // ------------------------------------------------------------------ COM

    const int SlgpRawPath = 0x4;

    [ComImport, Guid("00021401-0000-0000-C000-000000000046")]
    class ShellLink;

    [ComImport, Guid("000214F9-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IShellLinkW
    {
        void GetPath([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder pszFile, int cch, IntPtr pfd, int fFlags);
        void GetIDList(out IntPtr ppidl);
        void SetIDList(IntPtr pidl);
        void GetDescription([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder pszName, int cch);
        void SetDescription([MarshalAs(UnmanagedType.LPWStr)] string pszName);
        void GetWorkingDirectory([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder pszDir, int cch);
        void SetWorkingDirectory([MarshalAs(UnmanagedType.LPWStr)] string pszDir);
        void GetArguments([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder pszArgs, int cch);
        void SetArguments([MarshalAs(UnmanagedType.LPWStr)] string pszArgs);
        void GetHotkey(out short pwHotkey);
        void SetHotkey(short wHotkey);
        void GetShowCmd(out int piShowCmd);
        void SetShowCmd(int iShowCmd);
        void GetIconLocation([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder pszIconPath, int cch, out int piIcon);
        void SetIconLocation([MarshalAs(UnmanagedType.LPWStr)] string pszIconPath, int iIcon);
        void SetRelativePath([MarshalAs(UnmanagedType.LPWStr)] string pszPathRel, int dwReserved);
        void Resolve(IntPtr hwnd, int fFlags);
        void SetPath([MarshalAs(UnmanagedType.LPWStr)] string pszFile);
    }

    [ComImport, Guid("0000010b-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IPersistFile
    {
        void GetClassID(out Guid pClassID);
        [PreserveSig] int IsDirty();
        void Load([MarshalAs(UnmanagedType.LPWStr)] string pszFileName, int dwMode);
        void Save([MarshalAs(UnmanagedType.LPWStr)] string pszFileName, bool fRemember);
        void SaveCompleted([MarshalAs(UnmanagedType.LPWStr)] string pszFileName);
        void GetCurFile([MarshalAs(UnmanagedType.LPWStr)] out string ppszFileName);
    }
}
