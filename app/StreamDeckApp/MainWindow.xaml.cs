using System.Collections.Specialized;
using System.ComponentModel;
using System.Windows;
using System.Windows.Media;
using StreamDeckApp.Shell;

namespace StreamDeckApp;

public partial class MainWindow : Window
{
    static readonly Brush Connected = new SolidColorBrush(Color.FromRgb(46, 160, 90));
    static readonly Brush Disconnected = Brushes.Gray;

    readonly App _app = App.Current;

    public MainWindow()
    {
        InitializeComponent();
        LogList.ItemsSource = _app.Log.Lines;
        _app.Log.Lines.CollectionChanged += ScrollToEnd;
        _app.Link.StateChanged += OnLinkChanged;
        AutoStartBox.IsChecked = AutoStart.IsEnabled;
        UpdateStatus();
        Loaded += (_, _) => ScrollToEnd(null, null);
    }

    void OnLinkChanged() => Dispatcher.BeginInvoke(UpdateStatus);

    void UpdateStatus()
    {
        var link = _app.Link;
        var info = link.Info;
        if (link.IsConnected && info is not null)
        {
            StatusDot.Fill = Connected;
            StatusTitle.Text = $"{info.Name} conectada";
            var config = info.FromFile
                ? link.Config is not null ? "/deck.json (copia leída)" : "/deck.json (no se pudo leer)"
                : "la embebida del firmware";
            StatusDetail.Text =
                $"Protocolo {info.Protocol} · rejilla {info.Columns}×{info.Rows} · iconos de {info.IconSize} px · " +
                $"{info.Pages} página(s)\nConfiguración: {config}\n" +
                $"LittleFS: {info.FsUsed / 1024} KB usados de {info.FsTotal / 1024} KB";
            RefreshButton.IsEnabled = true;
        }
        else
        {
            StatusDot.Fill = Disconnected;
            StatusTitle.Text = "Buscando la placa…";
            StatusDetail.Text = "Conecta la placa por USB (el puerto de datos, con el firmware TinyUSB). " +
                                "La app se conecta sola, también tras un reinicio o una grabación.";
            RefreshButton.IsEnabled = false;
        }
    }

    void ScrollToEnd(object? sender, NotifyCollectionChangedEventArgs? e)
    {
        if (LogList.Items.Count > 0)
            LogList.ScrollIntoView(LogList.Items[^1]);
    }

    void Refresh_Click(object sender, RoutedEventArgs e) => _app.RefreshConfig();

    void Edit_Click(object sender, RoutedEventArgs e) => _app.OpenEditor();

    void Quit_Click(object sender, RoutedEventArgs e) => _app.Quit();

    void AutoStartBox_Click(object sender, RoutedEventArgs e)
    {
        try { AutoStart.Set(AutoStartBox.IsChecked == true); }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "StreamDeck", MessageBoxButton.OK, MessageBoxImage.Warning);
            AutoStartBox.IsChecked = AutoStart.IsEnabled;
        }
    }

    // Cerrar la ventana la oculta; la app sigue en la bandeja.
    protected override void OnClosing(CancelEventArgs e)
    {
        if (!_app.Exiting)
        {
            e.Cancel = true;
            Hide();
            return;
        }
        _app.Log.Lines.CollectionChanged -= ScrollToEnd;
        _app.Link.StateChanged -= OnLinkChanged;
        base.OnClosing(e);
    }
}
