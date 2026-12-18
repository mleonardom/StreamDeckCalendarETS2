using System.IO;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace StreamDeckApp.Editor;

/// <summary>
/// Conversión de imágenes al formato de icono de la placa: 80×80 RGB565, byte bajo primero, sin cabecera
/// (docs/protocolo-usb.md §6). Las transparencias se ven sobre negro, como en la placa.
/// </summary>
public static class IconImaging
{
    public const int Size = 80;
    public const int BlobBytes = Size * Size * 2;

    static readonly string[] ImageExtensions = [".png", ".jpg", ".jpeg", ".bmp", ".gif", ".tif", ".tiff", ".ico", ".webp"];

    public static bool IsImageFile(string path) =>
        ImageExtensions.Contains(Path.GetExtension(path), StringComparer.OrdinalIgnoreCase);

    /// <summary>
    /// Imagen de un archivo: si es una imagen, ella misma (en un .ico, el fotograma más grande); si es un
    /// programa, acceso directo, documento o carpeta, su icono de Windows a 256 px.
    /// </summary>
    public static BitmapSource Load(string path)
    {
        if (IsImageFile(path))
        {
            using var fs = File.OpenRead(path);
            var dec = BitmapDecoder.Create(fs, BitmapCreateOptions.PreservePixelFormat, BitmapCacheOption.OnLoad);
            var frame = dec.Frames.OrderByDescending(f => f.PixelWidth * f.PixelHeight).First();
            frame.Freeze();
            return frame;
        }
        return ShellIcon(path, 256);
    }

    /// <summary>
    /// Imagen → blob para la placa. <paramref name="inner"/> es el lado máximo del dibujo dentro de los
    /// 80 px (menos de 80 deja margen; los iconos de programa quedan mejor con 64).
    /// </summary>
    public static byte[] ToBlob(BitmapSource src, int inner = Size)
    {
        inner = Math.Clamp(inner, 16, Size);
        double scale = Math.Min((double)inner / src.PixelWidth, (double)inner / src.PixelHeight);
        double w = src.PixelWidth * scale, h = src.PixelHeight * scale;
        var rect = new Rect((Size - w) / 2, (Size - h) / 2, w, h);

        var visual = new DrawingVisual();
        RenderOptions.SetBitmapScalingMode(visual, BitmapScalingMode.HighQuality);
        using (var dc = visual.RenderOpen())
        {
            dc.DrawRectangle(Brushes.Black, null, new Rect(0, 0, Size, Size));
            dc.DrawImage(src, rect);
        }
        var rtb = new RenderTargetBitmap(Size, Size, 96, 96, PixelFormats.Pbgra32);
        rtb.Render(visual);

        var bgra = new byte[Size * Size * 4];
        rtb.CopyPixels(bgra, Size * 4, 0);
        var blob = new byte[BlobBytes];
        for (int i = 0, o = 0; i < bgra.Length; i += 4, o += 2)
        {
            // Fondo negro opaco: el premultiplicado ya es el color final.
            int b = bgra[i], g = bgra[i + 1], r = bgra[i + 2];
            int v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
            blob[o] = (byte)v;            // byte bajo primero
            blob[o + 1] = (byte)(v >> 8);
        }
        return blob;
    }

    /// <summary>Blob de la placa → imagen para mostrar (congelada, se puede usar desde cualquier hilo).</summary>
    public static BitmapSource FromBlob(byte[] blob)
    {
        var bgr = new byte[Size * Size * 3];
        for (int i = 0, o = 0; i < BlobBytes; i += 2, o += 3)
        {
            int v = blob[i] | (blob[i + 1] << 8);
            int r = (v >> 11) & 0x1F, g = (v >> 5) & 0x3F, b = v & 0x1F;
            bgr[o] = (byte)((b << 3) | (b >> 2));
            bgr[o + 1] = (byte)((g << 2) | (g >> 4));
            bgr[o + 2] = (byte)((r << 3) | (r >> 2));
        }
        var bmp = BitmapSource.Create(Size, Size, 96, 96, PixelFormats.Bgr24, null, bgr, Size * 3);
        bmp.Freeze();
        return bmp;
    }

    /// <summary>Nombre válido para la placa ([a-z0-9_-]{1,20}) a partir del de un archivo.</summary>
    public static string SanitizeName(string fileName)
    {
        var s = Path.GetFileNameWithoutExtension(fileName).ToLowerInvariant().Normalize(System.Text.NormalizationForm.FormD);
        var sb = new System.Text.StringBuilder();
        foreach (char c in s)
        {
            if (c is >= 'a' and <= 'z' or >= '0' and <= '9' or '_' or '-') sb.Append(c);
            else if (c is ' ' or '.') sb.Append('_');
            // las tildes (marcas combinantes) y lo demás se descartan
        }
        var name = sb.ToString().Trim('_');
        if (name.Length == 0) name = "icono";
        return name.Length > 20 ? name[..20] : name;
    }

    public static bool IsValidName(string name) =>
        name.Length is >= 1 and <= 20 && name.All(c => c is >= 'a' and <= 'z' or >= '0' and <= '9' or '_' or '-');

    // ------------------------------------------------------------------ icono del shell

    [ComImport, Guid("bcc18b79-ba16-442f-80c4-8a59c30c463b"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IShellItemImageFactory
    {
        [PreserveSig] int GetImage(SIZE size, int flags, out IntPtr phbm);
    }

    [StructLayout(LayoutKind.Sequential)]
    struct SIZE(int cx, int cy)
    {
        public int cx = cx, cy = cy;
    }

    [DllImport("shell32.dll", CharSet = CharSet.Unicode, PreserveSig = false)]
    static extern void SHCreateItemFromParsingName(string path, IntPtr pbc,
        [MarshalAs(UnmanagedType.LPStruct)] Guid riid, [MarshalAs(UnmanagedType.Interface)] out IShellItemImageFactory factory);

    [DllImport("gdi32.dll")]
    static extern bool DeleteObject(IntPtr hObject);

    const int SiigbfBiggerSizeOk = 0x1, SiigbfIconOnly = 0x4;

    /// <summary>Icono de Windows de un archivo, carpeta o elemento del shell (p. ej. shell:AppsFolder\…).</summary>
    public static BitmapSource ShellIcon(string path, int size)
    {
        SHCreateItemFromParsingName(path, IntPtr.Zero, typeof(IShellItemImageFactory).GUID, out var factory);
        try
        {
            int hr = factory.GetImage(new SIZE(size, size), SiigbfIconOnly | SiigbfBiggerSizeOk, out var hbm);
            Marshal.ThrowExceptionForHR(hr);
            try
            {
                // El HBITMAP viene premultiplicado; sin alfa queda exactamente «sobre negro», que es lo que se quiere.
                var src = Imaging.CreateBitmapSourceFromHBitmap(hbm, IntPtr.Zero, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions());
                src.Freeze();
                return src;
            }
            finally { DeleteObject(hbm); }
        }
        finally { Marshal.ReleaseComObject(factory); }
    }
}
