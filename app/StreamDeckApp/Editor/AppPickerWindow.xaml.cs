using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Threading;

namespace StreamDeckApp.Editor;

/// <summary>Lista de shell:AppsFolder con buscador. Los iconos se cargan después, poco a poco.</summary>
public partial class AppPickerWindow : Window
{
    // La lista no cambia mientras el editor está abierto; los iconos ya sacados se reutilizan.
    static List<AppEntry>? _cache;

    List<AppEntry> _all = [];

    public AppEntry? Selected { get; private set; }

    public AppPickerWindow()
    {
        InitializeComponent();
        Loaded += (_, _) =>
        {
            try { _all = _cache ??= AppCatalog.Load(); }
            catch (Exception ex)
            {
                MessageBox.Show(this, $"No se pudo leer la lista de apps:\n{ex.Message}", Title,
                    MessageBoxButton.OK, MessageBoxImage.Warning);
                Close();
                return;
            }
            ApplyFilter();
            SearchBox.Focus();
            Dispatcher.BeginInvoke(LoadIcons, DispatcherPriority.Background);
        };
    }

    // Un icono por vuelta, con prioridad baja: la ventana responde mientras tanto.
    void LoadIcons()
    {
        var next = _all.FirstOrDefault(a => !a.IconLoaded);
        if (next is null || !IsLoaded) return;
        next.IconLoaded = true;
        try { next.Icon = IconImaging.ShellIcon(next.ShellPath, 32); }
        catch { /* sin icono: se queda el recuadro vacío */ }
        Dispatcher.BeginInvoke(LoadIcons, DispatcherPriority.Background);
    }

    void ApplyFilter()
    {
        var words = SearchBox.Text.Split(' ', StringSplitOptions.RemoveEmptyEntries);
        AppsList.ItemsSource = _all
            .Where(a => words.All(w => a.Name.Contains(w, StringComparison.CurrentCultureIgnoreCase)))
            .ToList();
        if (AppsList.Items.Count > 0) AppsList.SelectedIndex = 0;
    }

    void SearchBox_TextChanged(object sender, TextChangedEventArgs e) => ApplyFilter();

    // Flechas desde el buscador: mueven la selección sin salir de él.
    void SearchBox_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        int n = AppsList.Items.Count;
        if (n == 0) return;
        int step = e.Key switch { Key.Down => 1, Key.Up => -1, Key.PageDown => 10, Key.PageUp => -10, _ => 0 };
        if (step == 0) return;
        AppsList.SelectedIndex = Math.Clamp(AppsList.SelectedIndex + step, 0, n - 1);
        AppsList.ScrollIntoView(AppsList.SelectedItem);
        e.Handled = true;
    }

    void AppsList_SelectionChanged(object sender, SelectionChangedEventArgs e) =>
        OkButton.IsEnabled = AppsList.SelectedItem is not null;

    void AppsList_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        if (e.OriginalSource is DependencyObject d && ItemsControl.ContainerFromElement(AppsList, d) is ListBoxItem)
            Ok_Click(sender, e);
    }

    void Ok_Click(object sender, RoutedEventArgs e)
    {
        if (AppsList.SelectedItem is not AppEntry app) return;
        Selected = app;
        DialogResult = true;
    }
}
