using System.ComponentModel;
using System.IO;
using System.Reflection;
using System.Text;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using Microsoft.Win32;
using StreamDeckApp.Protocol;

namespace StreamDeckApp.Editor;

public partial class EditorWindow : Window
{
    sealed record KindItem(ActionKind Kind, string Label);
    sealed record IconItem(string Name, ImageSource? Image, string Display);
    sealed record PageItem(string Value, string Label);

    static readonly string[] Palette =
        ["#2F6FB0", "#7A4FB5", "#3E8E5A", "#2A8C8C", "#C8752A", "#B03A3A", "#B0902F", "#5A6470", "#2B2B2B", "#C8C8C8"];

    static readonly KindItem[] KeyKinds =
    [
        new(ActionKind.None, "Nada (solo rótulo)"),
        new(ActionKind.Hotkey, "Atajo de teclado"),
        new(ActionKind.Media, "Tecla multimedia"),
        new(ActionKind.Page, "Cambiar de página"),
        new(ActionKind.Launch, "Abrir programa, archivo o web"),
        new(ActionKind.Text, "Escribir texto"),
        new(ActionKind.Mqtt, "Mensaje MQTT"),
    ];

    static KeyModel? _clipboard;

    readonly App _app = App.Current;
    readonly IconStore _icons = new();
    DeckModel _model = new();
    PageModel? _page;
    KeyModel? _key;
    EncoderSlot? _slot;
    ActionModel? _action;
    bool _dirty, _busy, _syncing, _validateQueued, _closeAfterSave;
    Point _dragStart;
    KeyModel? _dragKey;

    DeckLink Link => _app.Link;

    public EditorWindow()
    {
        InitializeComponent();
        KeyModel.IconResolver = _icons.Image;
        Observable.AnyChanged += OnModelChanged;
        MediaCombo.ItemsSource = Names.Media.Select(m => new { m.Name, m.Label }).ToList();
        foreach (var hex in Palette)
        {
            var b = new Button { Style = (Style)FindResource("Swatch"), Background = new SolidColorBrush(KeyModel.ParseColor(hex)), Tag = hex, ToolTip = hex };
            b.Click += (_, _) => SetColor(hex);
            Swatches.Children.Add(b);
        }
        _icons.Names.CollectionChanged += (_, _) => RefreshIconCombo();
        Loaded += async (_, _) => await LoadFromBoard();
    }

    protected override void OnClosed(EventArgs e)
    {
        StopCapture();
        Observable.AnyChanged -= OnModelChanged;
        KeyModel.IconResolver = null;
        base.OnClosed(e);
    }

    // ================================================================== cargar y guardar

    static string EmbeddedDefault()
    {
        using var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("DeckDefault.h")!;
        var h = new StreamReader(s).ReadToEnd();
        int a = h.IndexOf("R\"json(", StringComparison.Ordinal) + 7, b = h.IndexOf(")json\"", StringComparison.Ordinal);
        return h[a..b];
    }

    async Task LoadFromBoard()
    {
        if (!Link.IsConnected)
        {
            SetModel(DeckModel.Parse(Link.ConfigText ?? EmbeddedDefault()), dirty: false);
            Status("Sin placa: se puede editar, pero para guardar hay que conectarla.");
            return;
        }
        SetBusy("Leyendo la configuración de la placa…");
        var progress = new Progress<string>(t => BusyText.Text = t);
        try
        {
            var (text, icons) = await Task.Run(() => Link.Run(dev =>
            {
                var info = dev.Hello();
                string? t = info.FromFile ? Encoding.UTF8.GetString(dev.GetFile("/deck.json")) : null;
                return (t, IconStore.DownloadAll(dev, progress));
            }));
            _icons.SetFromBoard(icons);
            try
            {
                SetModel(DeckModel.Parse(text ?? EmbeddedDefault()), dirty: false);
            }
            catch (JsonException e)
            {
                Warn($"El /deck.json de la placa no es JSON válido ({e.Message}). Se abre la configuración por defecto.");
                SetModel(DeckModel.Parse(EmbeddedDefault()), dirty: true);
            }
            Status(text is null
                ? $"La placa usa la configuración embebida; al guardar se creará /deck.json. {icons.Count} icono(s)."
                : $"Leída de la placa: {_model.Pages.Count} página(s), {icons.Count} icono(s).");
        }
        catch (DeckException e)
        {
            Warn($"No se pudo leer la placa: {e.Message}");
            SetModel(DeckModel.Parse(Link.ConfigText ?? EmbeddedDefault()), dirty: false);
            Status("No se pudo leer la placa.");
        }
        finally { ClearBusy(); }
    }

    void SetModel(DeckModel model, bool dirty)
    {
        _model = model;
        _model.Renumber();
        PagesList.ItemsSource = _model.Pages;
        PagesList.SelectedIndex = 0;
        _dirty = dirty;
        UpdateTitle();
        Validate();
    }

    async void Save_Click(object sender, RoutedEventArgs e) => await Save();

    async Task<bool> Save()
    {
        CommitColorBox();
        var problems = _model.Validate(_icons.Exists);
        if (problems.Count > 0)
        {
            Warn("Hay que corregir esto antes de guardar:\n\n• " + string.Join("\n• ", problems.Take(15)));
            return false;
        }
        if (!Link.IsConnected)
        {
            Warn("La placa no está conectada.");
            return false;
        }

        var json = _model.ToJson();
        var bytes = new UTF8Encoding(false).GetBytes(json);
        var used = _model.UsedIcons().ToList();
        var uploads = _icons.ToUpload(used);
        var orphans = _icons.Orphans(used);
        var uploaded = new List<string>();
        var deleted = new List<string>();

        SetBusy("Guardando…");
        var progress = new Progress<string>(t => BusyText.Text = t);
        IProgress<string> p = progress;
        try
        {
            await Task.Run(() => Link.Run(dev =>
            {
                for (int i = 0; i < uploads.Count; i++)
                {
                    p.Report($"Subiendo icono «{uploads[i].Name}» ({i + 1}/{uploads.Count})…");
                    dev.PutFile($"/icons/{uploads[i].Name}.bin", uploads[i].Blob);
                    lock (uploaded) uploaded.Add(uploads[i].Name);
                }
                p.Report($"Subiendo deck.json ({bytes.Length / 1024.0:0.0} KB)…");
                dev.PutFile("/deck.json", bytes);
                p.Report("Aplicando la configuración…");
                dev.Reload();
                foreach (var o in orphans)
                {
                    p.Report($"Borrando el icono sin usar «{o}»…");
                    dev.Delete($"/icons/{o}.bin");
                    lock (deleted) deleted.Add(o);
                }
                return true;
            }));

            Link.SetConfigText(json);
            _dirty = false;
            UpdateTitle();
            var extra = (uploads.Count > 0 ? $", {uploads.Count} icono(s) subido(s)" : "") +
                        (orphans.Count > 0 ? $", {orphans.Count} sin usar borrado(s)" : "");
            Status($"Guardado en la placa a las {DateTime.Now:HH:mm}: {_model.Pages.Count} página(s){extra}.");
            _app.Log.Add($"Editor: configuración guardada ({_model.Pages.Count} páginas{extra}).");
            return true;
        }
        catch (DeckException ex) when (ex.Status == 6)
        {
            Warn($"La placa rechazó la configuración y sigue con la anterior:\n\n{ex.Message}");
            return false;
        }
        catch (DeckException ex)
        {
            Warn($"No se pudo guardar: {ex.Message}");
            return false;
        }
        finally
        {
            foreach (var n in uploaded) _icons.MarkUploaded(n);
            foreach (var n in deleted) _icons.MarkDeleted(n);
            ClearBusy();
        }
    }

    async void Revert_Click(object sender, RoutedEventArgs e)
    {
        if (_dirty && MessageBox.Show(this, "¿Descartar los cambios y volver a leer la configuración de la placa?",
                "Editor de la Deck", MessageBoxButton.OKCancel, MessageBoxImage.Question) != MessageBoxResult.OK)
            return;
        await LoadFromBoard();
    }

    void ImportJson_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new OpenFileDialog { Filter = "Configuración de la Deck (*.json)|*.json|Todos los archivos|*.*" };
        if (dlg.ShowDialog(this) != true) return;
        try
        {
            SetModel(DeckModel.Parse(File.ReadAllText(dlg.FileName)), dirty: true);
            Status($"Importado {Path.GetFileName(dlg.FileName)}. Aún no está en la placa: pulsa Guardar.");
        }
        catch (Exception ex) when (ex is JsonException or IOException)
        {
            Warn($"No se pudo importar: {ex.Message}");
        }
    }

    void ExportJson_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new SaveFileDialog { Filter = "Configuración de la Deck (*.json)|*.json", FileName = "deck.json" };
        if (dlg.ShowDialog(this) != true) return;
        File.WriteAllText(dlg.FileName, _model.ToJson(), new UTF8Encoding(false));
        Status($"Exportado a {dlg.FileName} (los iconos se quedan en la placa).");
    }

    protected override async void OnClosing(CancelEventArgs e)
    {
        if (_busy) { e.Cancel = true; return; }
        if (!_dirty || _closeAfterSave) { base.OnClosing(e); return; }
        var r = MessageBox.Show(this, "Hay cambios sin guardar. ¿Guardarlos en la placa?", "Editor de la Deck",
            MessageBoxButton.YesNoCancel, MessageBoxImage.Question);
        if (r == MessageBoxResult.No) { base.OnClosing(e); return; }
        e.Cancel = true;
        if (r == MessageBoxResult.Yes && await Save())
        {
            _closeAfterSave = true;
            Close();
        }
    }

    // ================================================================== estado

    void OnModelChanged()
    {
        if (!_dirty)
        {
            _dirty = true;
            UpdateTitle();
        }
        // Validar una vez por ráfaga de cambios (cada pulsación de tecla en un campo cambia algo).
        if (_validateQueued) return;
        _validateQueued = true;
        Dispatcher.BeginInvoke(() =>
        {
            _validateQueued = false;
            Validate();
            UpdateActionPanels();
            RefreshPageComboLabels();
        }, System.Windows.Threading.DispatcherPriority.Background);
    }

    void Validate()
    {
        var problems = _model.Validate(_icons.Exists);
        ProblemsList.ItemsSource = problems;
        ProblemsBar.Visibility = problems.Count > 0 ? Visibility.Visible : Visibility.Collapsed;
    }

    void UpdateTitle() => Title = "Editor de la Deck" + (_dirty ? " •  cambios sin guardar" : "");

    void Status(string text) => StatusText.Text = text;

    void Warn(string text) => MessageBox.Show(this, text, "Editor de la Deck", MessageBoxButton.OK, MessageBoxImage.Warning);

    void SetBusy(string text)
    {
        _busy = true;
        BusyText.Text = text;
        BusyOverlay.Visibility = Visibility.Visible;
    }

    void ClearBusy()
    {
        _busy = false;
        BusyOverlay.Visibility = Visibility.Collapsed;
    }

    // ================================================================== páginas

    void PagesList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        _page = PagesList.SelectedItem as PageModel;
        PageNameBox.DataContext = _page;
        KeysList.ItemsSource = _page?.Keys;
        Enc1List.ItemsSource = _page?.Encoder1;
        Enc2List.ItemsSource = _page?.Encoder2;
        ShowNothing();
    }

    void SelectPage(int index)
    {
        PagesList.SelectedIndex = Math.Clamp(index, 0, _model.Pages.Count - 1);
        PagesList.ScrollIntoView(PagesList.SelectedItem);
    }

    void PagesChanged()
    {
        _model.Renumber();
        OnModelChanged();
    }

    void AddPage_Click(object sender, RoutedEventArgs e)
    {
        if (_model.Pages.Count >= DeckModel.MaxPages) { Warn($"Máximo {DeckModel.MaxPages} páginas."); return; }
        int at = PagesList.SelectedIndex + 1;
        _model.InsertPage(at, new PageModel { Name = $"Página {_model.Pages.Count + 1}" });
        PagesChanged();
        SelectPage(at);
        PageNameBox.Focus();
        PageNameBox.SelectAll();
    }

    void DuplicatePage_Click(object sender, RoutedEventArgs e)
    {
        if (_page is null) return;
        if (_model.Pages.Count >= DeckModel.MaxPages) { Warn($"Máximo {DeckModel.MaxPages} páginas."); return; }
        int at = PagesList.SelectedIndex + 1;
        var copy = _page.Clone();
        copy.Name = Truncate(_page.Name + " 2", DeckModel.MaxLabelBytes);
        _model.InsertPage(at, copy);
        PagesChanged();
        SelectPage(at);
    }

    void RemovePage_Click(object sender, RoutedEventArgs e)
    {
        if (_page is null) return;
        if (_model.Pages.Count == 1) { Warn("Tiene que quedar al menos una página."); return; }
        bool empty = _page.Keys.All(k => k.IsEmpty);
        if (!empty && MessageBox.Show(this, $"¿Eliminar la página «{_page.Name}» con todas sus teclas?",
                "Editor de la Deck", MessageBoxButton.OKCancel, MessageBoxImage.Question) != MessageBoxResult.OK)
            return;
        int i = PagesList.SelectedIndex;
        _model.RemovePage(i);
        PagesChanged();
        SelectPage(i);
    }

    void PageUp_Click(object sender, RoutedEventArgs e) => MovePage(-1);
    void PageDown_Click(object sender, RoutedEventArgs e) => MovePage(+1);

    void MovePage(int delta)
    {
        int i = PagesList.SelectedIndex, to = i + delta;
        if (i < 0 || to < 0 || to >= _model.Pages.Count) return;
        _model.MovePage(i, to);
        PagesChanged();
        SelectPage(to);
    }

    // ================================================================== selección

    void KeysList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_syncing || KeysList.SelectedItem is not KeyModel k) return;
        _syncing = true;
        Enc1List.SelectedItem = null;
        Enc2List.SelectedItem = null;
        _syncing = false;
        ShowKey(k);
    }

    void EncList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_syncing || ((ListBox)sender).SelectedItem is not EncoderSlot s) return;
        _syncing = true;
        KeysList.SelectedItem = null;
        (sender == Enc1List ? Enc2List : Enc1List).SelectedItem = null;
        _syncing = false;
        ShowSlot(s);
    }

    void ShowNothing()
    {
        _key = null;
        _slot = null;
        _action = null;
        PropsTitle.Text = "Selecciona una tecla";
        PropsHint.Visibility = Visibility.Visible;
        KeyPanel.Visibility = Visibility.Collapsed;
        ActionPanel.Visibility = Visibility.Collapsed;
    }

    void ShowKey(KeyModel k)
    {
        _key = k;
        _slot = null;
        int index = _page?.Keys.IndexOf(k) ?? 0;
        PropsTitle.Text = $"Tecla {index + 1}  (fila {index / 5 + 1}, columna {index % 5 + 1})";
        PropsHint.Visibility = Visibility.Collapsed;
        KeyPanel.DataContext = k;
        KeyPanel.Visibility = Visibility.Visible;
        ColorBox.Text = k.Color ?? "";
        RefreshIconCombo();
        ShowAction(k.Action, encoder: false);
    }

    void ShowSlot(EncoderSlot s)
    {
        _key = null;
        _slot = s;
        PropsTitle.Text = $"Encoder {s.Encoder + 1}: {s.InputName.ToLowerInvariant()}";
        PropsHint.Visibility = Visibility.Collapsed;
        KeyPanel.Visibility = Visibility.Collapsed;
        ShowAction(s.Action, encoder: true);
    }

    void ShowAction(ActionModel a, bool encoder)
    {
        _action = a;
        _syncing = true;
        // Sin DataContext mientras se cambian las listas: si no, los ComboBox escriben null en la acción.
        ActionPanel.DataContext = null;
        var kinds = encoder
            ? KeyKinds.Prepend(new KindItem(ActionKind.Default, $"Por defecto ({_slot!.DefaultText})")).ToArray()
            : KeyKinds;
        KindCombo.ItemsSource = kinds;
        KindCombo.SelectedValue = a.Kind;
        PageCombo.ItemsSource = PageItems();
        ActionPanel.DataContext = a;
        _syncing = false;
        ActionPanel.Visibility = Visibility.Visible;
        UpdateActionPanels();
    }

    List<PageItem> PageItems()
    {
        var list = new List<PageItem> { new("next", "Página siguiente"), new("prev", "Página anterior"), new("home", "Página de inicio") };
        for (int i = 0; i < _model.Pages.Count; i++)
            list.Add(new PageItem(i.ToString(), $"Página {i + 1}: {_model.Pages[i].Name}"));
        return list;
    }

    void RefreshPageComboLabels()
    {
        if (_action is not { Kind: ActionKind.Page }) return;
        var items = PageItems();
        var old = PageCombo.ItemsSource as List<PageItem>;
        if (old is not null && old.SequenceEqual(items)) return;
        _syncing = true;
        ActionPanel.DataContext = null;
        PageCombo.ItemsSource = items;
        ActionPanel.DataContext = _action;
        _syncing = false;
    }

    void KindCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_syncing || _action is null || KindCombo.SelectedValue is not ActionKind kind) return;
        _action.Kind = kind;
        if (kind == ActionKind.Media && !Names.IsMedia(_action.Media)) _action.Media = "playpause";
        if (kind == ActionKind.Hotkey) Dispatcher.BeginInvoke(() => CaptureBox.Focus());
        UpdateActionPanels();
    }

    void UpdateActionPanels()
    {
        var a = _action;
        if (a is null) return;
        HotkeyPanel.Visibility = Vis(a.Kind == ActionKind.Hotkey);
        MediaPanel.Visibility = Vis(a.Kind == ActionKind.Media);
        PagePanel.Visibility = Vis(a.Kind == ActionKind.Page);
        MqttPanel.Visibility = Vis(a.Kind == ActionKind.Mqtt);
        LaunchPanel.Visibility = Vis(a.Kind == ActionKind.Launch);
        TextPanel.Visibility = Vis(a.Kind == ActionKind.Text);
        ProgramIconButton.IsEnabled = _key is not null && a.Kind == ActionKind.Launch && a.Path.Trim().Length > 0;

        var problem = a.Check(_model.Pages.Count);
        if (a.Kind == ActionKind.Hotkey)
        {
            HotkeyProblem.Text = problem ?? "";
            ActionProblem.Text = "";
            WinCheck.IsChecked = HasWin(a.Keys);
            if (!CaptureBox.IsKeyboardFocused)
                CaptureBox.Text = a.Keys.Length > 0 ? Names.PrettyHotkey(a.Keys) : "Haz clic aquí y pulsa la combinación";
        }
        else
        {
            ActionProblem.Text = problem ?? "";
        }
    }

    static Visibility Vis(bool v) => v ? Visibility.Visible : Visibility.Collapsed;

    // ================================================================== atajos de teclado

    // Mientras el cuadro tiene el foco, un gancho de teclado (KeyCapture) se queda las teclas antes que
    // Windows: si no, Win+Mayús+S abriría el recorte en vez de guardarse. Con el gancho, los
    // modificadores se siguen a mano, porque Windows no llega a verlos pulsados.
    KeyCapture? _capture;
    readonly HashSet<string> _heldMods = [];

    void CaptureBox_GotFocus(object sender, KeyboardFocusChangedEventArgs e)
    {
        CaptureBox.Text = "Pulsa la combinación…";
        _heldMods.Clear();
        _capture ??= KeyCapture.TryStart(OnHookKey, () => IsActive && CaptureBox.IsKeyboardFocused);
    }

    void CaptureBox_LostFocus(object sender, KeyboardFocusChangedEventArgs e)
    {
        StopCapture();
        UpdateActionPanels();
    }

    void StopCapture()
    {
        _capture?.Dispose();
        _capture = null;
        _heldMods.Clear();
    }

    bool OnHookKey(Key key, bool down)
    {
        if (_action is null) return false;
        if (Names.ModifierName(key) is { } mod)
        {
            if (down) _heldMods.Add(mod); else _heldMods.Remove(mod);
        }
        if (down) Capture(key, OrderedMods(_heldMods.Contains));
        return true;
    }

    // Sin gancho (si Windows lo negara) queda la captura de WPF, que no ve los atajos del sistema.
    void CaptureBox_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (_action is null) return;
        e.Handled = true;
        if (_capture is not null) return;
        var key = e.Key switch { Key.System => e.SystemKey, Key.ImeProcessed => e.ImeProcessedKey, _ => e.Key };
        var m = Keyboard.Modifiers;
        Capture(key, OrderedMods(mod => mod switch
        {
            "ctrl" => m.HasFlag(ModifierKeys.Control),
            "shift" => m.HasFlag(ModifierKeys.Shift),
            "alt" => m.HasFlag(ModifierKeys.Alt),
            _ => m.HasFlag(ModifierKeys.Windows),
        }));
    }

    List<string> OrderedMods(Func<string, bool> held)
    {
        var mods = new List<string>();
        foreach (var mod in new[] { "ctrl", "shift", "alt", "win" })
            if (held(mod) || (mod == "win" && WinCheck.IsChecked == true)) mods.Add(mod);
        return mods;
    }

    void Capture(Key key, List<string> mods)
    {
        if (_action is null) return;
        if (Names.IsModifier(key))
        {
            CaptureBox.Text = mods.Count > 0 ? Names.PrettyHotkey(string.Join("+", mods)) + "+…" : "Pulsa la combinación…";
            return;
        }
        var name = Names.KeyName(key);
        if (name is null)
        {
            CaptureBox.Text = $"La tecla {key} no se puede mandar";
            return;
        }
        mods.Add(name);
        _action.Keys = string.Join("+", mods);
        CaptureBox.Text = Names.PrettyHotkey(_action.Keys);
    }

    static bool HasWin(string keys) =>
        keys.Split('+').Any(t => t.Trim().ToLowerInvariant() is "win" or "gui" or "meta");

    void WinCheck_Click(object sender, RoutedEventArgs e)
    {
        if (_action is null) return;
        var parts = _action.Keys.Split('+', StringSplitOptions.RemoveEmptyEntries)
            .Where(t => t.Trim().ToLowerInvariant() is not ("win" or "gui" or "meta")).ToList();
        if (WinCheck.IsChecked == true) parts.Insert(0, "win");
        _action.Keys = string.Join("+", parts);
    }

    // ================================================================== color

    void SetColor(string? hex)
    {
        if (_key is null) return;
        _key.Color = hex;
        ColorBox.Text = _key.Color ?? "";
    }

    void DefaultColor_Click(object sender, RoutedEventArgs e) => SetColor(null);

    void PickColor_Click(object sender, RoutedEventArgs e)
    {
        if (_key is null) return;
        var c = KeyModel.ParseColor(_key.Color ?? KeyModel.DefaultColor);
        using var dlg = new System.Windows.Forms.ColorDialog { FullOpen = true, Color = System.Drawing.Color.FromArgb(c.R, c.G, c.B) };
        if (dlg.ShowDialog() == System.Windows.Forms.DialogResult.OK)
            SetColor($"#{dlg.Color.R:X2}{dlg.Color.G:X2}{dlg.Color.B:X2}");
    }

    void ColorBox_KeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Enter) CommitColorBox();
    }

    void ColorBox_Commit(object sender, RoutedEventArgs e) => CommitColorBox();

    void CommitColorBox()
    {
        if (_key is null) return;
        var t = ColorBox.Text.Trim();
        if (t.Length == 6 && !t.StartsWith('#')) t = "#" + t;
        if (t.Length == 0) SetColor(null);
        else if (KeyModel.IsValidColor(t)) SetColor(t);
        else ColorBox.Text = _key.Color ?? "";
    }

    // ================================================================== iconos

    void RefreshIconCombo()
    {
        if (_key is null) return;
        _syncing = true;
        var items = new List<IconItem> { new("", null, "(sin icono)") };
        items.AddRange(_icons.Names.Select(n => new IconItem(n, _icons.Image(n), n)));
        IconCombo.ItemsSource = items;
        IconCombo.SelectedItem = items.FirstOrDefault(i => i.Name == _key.Icon)
            ?? (_key.Icon.Length > 0 ? null : items[0]);
        _syncing = false;
    }

    void IconCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_syncing || _key is null || IconCombo.SelectedItem is not IconItem item) return;
        _key.Icon = item.Name;
    }

    void RemoveIcon_Click(object sender, RoutedEventArgs e)
    {
        if (_key is null) return;
        _key.Icon = "";
        RefreshIconCombo();
    }

    void ImportIcon_Click(object sender, RoutedEventArgs e)
    {
        if (_key is null) return;
        var dlg = new OpenFileDialog
        {
            Filter = "Imágenes y programas|*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.ico;*.tif;*.tiff;*.webp;*.exe;*.lnk|Todos los archivos|*.*",
            DereferenceLinks = false,
        };
        if (dlg.ShowDialog(this) == true) ImportIconFor(_key, dlg.FileName);
    }

    void ProgramIcon_Click(object sender, RoutedEventArgs e)
    {
        if (_key is null || _action is null) return;
        var target = ResolveLaunchTarget(_action.Path);
        if (target is null)
        {
            Warn($"No encuentro «{_action.Path}» para sacar su icono. Usa «Importar…» con el .exe o una imagen.");
            return;
        }
        ImportIconFor(_key, target);
    }

    /// <summary>Ruta completa de lo que abre una acción: tal cual, buscada en el PATH, o la URL.</summary>
    static string? ResolveLaunchTarget(string path)
    {
        path = Environment.ExpandEnvironmentVariables(path.Trim().Trim('"'));
        if (path.Length == 0) return null;
        if (File.Exists(path) || Directory.Exists(path)) return Path.GetFullPath(path);
        if (Uri.TryCreate(path, UriKind.Absolute, out var u) && !u.IsFile) return path;
        if (path.IndexOfAny(['\\', '/']) >= 0) return null;
        var dirs = (Environment.GetEnvironmentVariable("PATH") ?? "").Split(';', StringSplitOptions.RemoveEmptyEntries)
            .Prepend(Environment.SystemDirectory);
        foreach (var d in dirs)
            foreach (var cand in new[] { path, path + ".exe" })
            {
                try
                {
                    var full = Path.Combine(d.Trim(), cand);
                    if (File.Exists(full)) return full;
                }
                catch (ArgumentException) { }
            }
        return null;
    }

    /// <param name="nameHint">Nombre para el icono cuando la ruta no da uno (p. ej. shell:AppsFolder\…).</param>
    bool ImportIconFor(KeyModel key, string file, string? nameHint = null)
    {
        try
        {
            var src = IconImaging.Load(file);
            var blob = IconImaging.ToBlob(src, IconImaging.IsImageFile(file) ? IconImaging.Size : 64);
            var name = _icons.FindSame(blob);
            if (name is null)
            {
                var baseName = !string.IsNullOrWhiteSpace(nameHint) ? nameHint
                    : Uri.TryCreate(file, UriKind.Absolute, out var u) && !u.IsFile
                        ? (u.Host.Length > 0 ? u.Host : key.Label.Length > 0 ? key.Label : "app")
                        : Path.GetFileName(file);
                name = _icons.FreeName(baseName);
                _icons.Add(name, blob);
            }
            key.Icon = name;
            key.RefreshIcon();
            if (key == _key) RefreshIconCombo();
            Validate();
            Status($"Icono «{name}» listo; se subirá al guardar.");
            return true;
        }
        catch (Exception ex)
        {
            Warn($"No se pudo sacar un icono de «{Path.GetFileName(file)}»:\n{ex.Message}");
            return false;
        }
    }

    // ================================================================== copiar, pegar, arrastrar

    void CopyKey_Click(object sender, RoutedEventArgs e) => CopyKey();
    void PasteKey_Click(object sender, RoutedEventArgs e) => PasteKey();
    void ClearKey_Click(object sender, RoutedEventArgs e) => ClearKey();

    void CopyKey()
    {
        if (_key is null) return;
        _clipboard = _key.Clone();
        Status("Tecla copiada.");
    }

    void PasteKey()
    {
        if (_key is null || _clipboard is null) return;
        _key.CopyFrom(_clipboard);
        ShowKey(_key);
    }

    void ClearKey()
    {
        if (_key is null) return;
        _key.Clear();
        ShowKey(_key);
    }

    void KeysList_KeyDown(object sender, KeyEventArgs e)
    {
        bool ctrl = Keyboard.Modifiers == ModifierKeys.Control;
        if (e.Key == Key.Delete) { ClearKey(); e.Handled = true; }
        else if (ctrl && e.Key == Key.C) { CopyKey(); e.Handled = true; }
        else if (ctrl && e.Key == Key.V) { PasteKey(); e.Handled = true; }
    }

    static KeyModel? KeyAt(object source) =>
        (source as FrameworkElement)?.DataContext as KeyModel
        ?? ((source as FrameworkContentElement)?.DataContext as KeyModel);

    void KeysList_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        _dragStart = e.GetPosition(KeysList);
        _dragKey = KeyAt(e.OriginalSource);
    }

    void KeysList_PreviewMouseMove(object sender, MouseEventArgs e)
    {
        if (_dragKey is null || e.LeftButton != MouseButtonState.Pressed) return;
        var d = e.GetPosition(KeysList) - _dragStart;
        if (Math.Abs(d.X) < SystemParameters.MinimumHorizontalDragDistance &&
            Math.Abs(d.Y) < SystemParameters.MinimumVerticalDragDistance) return;
        var k = _dragKey;
        _dragKey = null;
        if (k.IsEmpty) return;
        DragDrop.DoDragDrop(KeysList, new DataObject(typeof(KeyModel), k), DragDropEffects.Move);
    }

    void KeysList_DragOver(object sender, DragEventArgs e)
    {
        e.Effects = e.Data.GetDataPresent(typeof(KeyModel)) ? DragDropEffects.Move
            : e.Data.GetDataPresent(DataFormats.FileDrop) ? DragDropEffects.Copy
            : DragDropEffects.None;
        e.Handled = true;
    }

    void KeysList_Drop(object sender, DragEventArgs e)
    {
        var target = KeyAt(e.OriginalSource);
        if (target is null) return;
        if (e.Data.GetData(typeof(KeyModel)) is KeyModel source)
        {
            if (source != target)
            {
                var tmp = target.Clone();
                target.CopyFrom(source);
                source.CopyFrom(tmp);
            }
        }
        else if (e.Data.GetData(DataFormats.FileDrop) is string[] { Length: > 0 } files)
        {
            var file = files[0];
            if (!ImportIconFor(target, file)) return;
            // Un programa o documento soltado en una tecla sin acción: que lo abra.
            if (!IconImaging.IsImageFile(file) && target.Action.Kind == ActionKind.None)
            {
                target.Action.Kind = ActionKind.Launch;
                SetLaunchTarget(target.Action, file);
                if (target.Label.Length == 0)
                    target.Label = Truncate(Path.GetFileNameWithoutExtension(file), DeckModel.MaxLabelBytes);
            }
        }
        KeysList.SelectedItem = target;
        ShowKey(target);
        e.Handled = true;
    }

    // ================================================================== abrir

    void BrowseLaunch_Click(object sender, RoutedEventArgs e)
    {
        if (_action is null) return;
        var dlg = new OpenFileDialog
        {
            Filter = "Programas|*.exe;*.lnk;*.bat;*.cmd|Todos los archivos|*.*",
            DereferenceLinks = false,
        };
        if (dlg.ShowDialog(this) != true) return;
        SetLaunchTarget(_action, dlg.FileName);
        if (_key is not null && _key.Label.Length == 0)
            _key.Label = Truncate(Path.GetFileNameWithoutExtension(dlg.FileName), DeckModel.MaxLabelBytes);
    }

    /// <summary>
    /// Pone el archivo en la acción. Si es un acceso directo, guarda su DESTINO (y sus argumentos):
    /// así borrar el acceso del escritorio no rompe la tecla. Si no se puede leer (apps de la Store,
    /// algunos de Office), se guarda el acceso tal cual y se avisa.
    /// </summary>
    void SetLaunchTarget(ActionModel action, string file)
    {
        if (Shortcuts.IsShortcut(file))
        {
            if (Shortcuts.Resolve(file) is { } t)
            {
                action.Path = t.Path;
                action.Args = t.Args;
                Status($"Acceso directo leído: la tecla abre «{t.Path}», no el acceso.");
                return;
            }
            Status("Este acceso directo no apunta a un archivo normal: se guarda tal cual, no lo borres. " +
                   "Para apps de la Store, mejor «Elegir app…».");
        }
        action.Path = file;
        action.Args = "";
    }

    void PickApp_Click(object sender, RoutedEventArgs e)
    {
        if (_action is null) return;
        var dlg = new AppPickerWindow { Owner = this };
        if (dlg.ShowDialog() != true || dlg.Selected is not { } app) return;
        _action.Path = app.LaunchPath;
        _action.Args = "";
        if (_key is null) return;
        if (_key.Label.Length == 0) _key.Label = Truncate(app.Name, DeckModel.MaxLabelBytes);
        ImportIconFor(_key, app.ShellPath, app.Name);
    }

    static string Truncate(string s, int maxBytes)
    {
        while (Encoding.UTF8.GetByteCount(s) > maxBytes) s = s[..^1];
        return s;
    }
}
