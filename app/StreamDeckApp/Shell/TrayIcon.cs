using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using StreamDeckApp.Protocol;
using Forms = System.Windows.Forms;

namespace StreamDeckApp.Shell;

/// <summary>Icono de la bandeja: muestra si la placa está conectada y da acceso a la ventana.</summary>
public sealed class TrayIcon : IDisposable
{
    readonly Forms.NotifyIcon _icon;
    readonly Forms.ToolStripMenuItem _status;
    readonly Icon _on, _off;
    bool? _connected;

    public TrayIcon(Action open, Action edit, Action refresh, Action quit)
    {
        _on = Draw(connected: true);
        _off = Draw(connected: false);

        _status = new Forms.ToolStripMenuItem("Buscando la placa…") { Enabled = false };
        var menu = new Forms.ContextMenuStrip();
        menu.Items.Add(_status);
        menu.Items.Add(new Forms.ToolStripSeparator());
        menu.Items.Add("Abrir", null, (_, _) => open());
        menu.Items.Add("Editar la Deck…", null, (_, _) => edit());
        menu.Items.Add("Releer configuración", null, (_, _) => refresh());
        menu.Items.Add(new Forms.ToolStripSeparator());
        menu.Items.Add("Salir", null, (_, _) => quit());

        _icon = new Forms.NotifyIcon
        {
            Icon = _off,
            Text = "StreamDeck: buscando la placa",
            ContextMenuStrip = menu,
            Visible = true,
        };
        _icon.MouseClick += (_, e) => { if (e.Button == Forms.MouseButtons.Left) open(); };
    }

    public void Update(DeckLink link)
    {
        var info = link.Info;
        bool connected = link.IsConnected && info is not null;
        var text = connected
            ? $"{info!.Name}: conectada, {info.Pages} página(s)"
            : "Buscando la placa…";
        _status.Text = text;
        _icon.Text = Truncate("StreamDeck: " + text, 127);
        _icon.Icon = connected ? _on : _off;

        // Globo solo cuando cambia el estado, no en el arranque.
        if (_connected is not null && _connected != connected)
            _icon.ShowBalloonTip(2000, "StreamDeck", connected ? $"{info!.Name} conectada" : "Placa desconectada",
                Forms.ToolTipIcon.None);
        _connected = connected;
    }

    static string Truncate(string s, int max) => s.Length <= max ? s : s[..max];

    /// <summary>Un mini Stream Deck: 3×2 teclas, de color si hay conexión y grises si no.</summary>
    static Icon Draw(bool connected)
    {
        const int S = 32;
        using var bmp = new Bitmap(S, S);
        using (var g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(Color.Transparent);
            using (var body = RoundRect(new RectangleF(1, 5, S - 2, S - 10), 5))
            using (var bodyBrush = new SolidBrush(Color.FromArgb(32, 32, 36)))
                g.FillPath(bodyBrush, body);

            Color[] keys = connected
                ? [Color.FromArgb(47, 111, 176), Color.FromArgb(46, 160, 90), Color.FromArgb(220, 130, 40),
                   Color.FromArgb(170, 70, 170), Color.FromArgb(200, 60, 60), Color.FromArgb(60, 170, 190)]
                : [.. Enumerable.Repeat(Color.FromArgb(110, 110, 115), 6)];
            for (int r = 0; r < 2; r++)
                for (int c = 0; c < 3; c++)
                {
                    using var b = new SolidBrush(keys[r * 3 + c]);
                    using var p = RoundRect(new RectangleF(4 + c * 8.5f, 8.5f + r * 8f, 6.5f, 6.5f), 1.5f);
                    g.FillPath(b, p);
                }
        }
        var h = bmp.GetHicon();
        var icon = (Icon)Icon.FromHandle(h).Clone();
        DestroyIcon(h);
        return icon;
    }

    static GraphicsPath RoundRect(RectangleF r, float radius)
    {
        var p = new GraphicsPath();
        float d = radius * 2;
        p.AddArc(r.X, r.Y, d, d, 180, 90);
        p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
        p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        p.CloseFigure();
        return p;
    }

    [DllImport("user32.dll")]
    static extern bool DestroyIcon(IntPtr handle);

    public void Dispose()
    {
        _icon.Visible = false;
        _icon.Dispose();
        _on.Dispose();
        _off.Dispose();
    }
}
