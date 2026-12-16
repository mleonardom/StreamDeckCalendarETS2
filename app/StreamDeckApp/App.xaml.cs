using System.Windows;
using StreamDeckApp.Actions;
using StreamDeckApp.Protocol;
using StreamDeckApp.Shell;

namespace StreamDeckApp;

public partial class App : Application
{
    const string InstanceMutex = "StreamDeckApp.Instancia";
    const string ShowEvent = "StreamDeckApp.Mostrar";
    public const string HiddenArg = "--oculta";

    Mutex? _single;
    EventWaitHandle? _showSignal;
    TrayIcon? _tray;
    MainWindow? _window;

    public static new App Current => (App)Application.Current;

    public AppLog Log { get; } = new();
    public DeckLink Link { get; private set; } = null!;
    public ActionRunner Runner { get; private set; } = null!;
    public bool Exiting { get; private set; }

    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        // Una sola instancia: si ya hay otra, que muestre su ventana y salir.
        _single = new Mutex(true, InstanceMutex, out bool first);
        if (!first)
        {
            try { EventWaitHandle.OpenExisting(ShowEvent).Set(); } catch { }
            Shutdown();
            return;
        }
        _showSignal = new EventWaitHandle(false, EventResetMode.AutoReset, ShowEvent);
        new Thread(() =>
        {
            while (_showSignal.WaitOne())
                Dispatcher.BeginInvoke(ShowWindow);
        }) { IsBackground = true, Name = "Mostrar ventana" }.Start();

        Runner = new ActionRunner();
        Runner.Log += Log.Add;

        Link = new DeckLink();
        Link.Log += Log.Add;
        Link.DeckEvent += ev =>
        {
            Log.Add(ev.ToString());
            Runner.Handle(ev, Link.Config);
        };
        Link.StateChanged += () => Dispatcher.BeginInvoke(() => _tray?.Update(Link));

        _tray = new TrayIcon(ShowWindow, OpenEditor, RefreshConfig, Quit);
        _tray.Update(Link);

        if (!e.Args.Contains(HiddenArg, StringComparer.OrdinalIgnoreCase))
            ShowWindow();
    }

    public void ShowWindow()
    {
        if (Exiting) return;
        _window ??= new MainWindow();
        _window.Show();
        if (_window.WindowState == WindowState.Minimized) _window.WindowState = WindowState.Normal;
        _window.Activate();
    }

    Editor.EditorWindow? _editor;

    public void OpenEditor()
    {
        if (Exiting) return;
        if (_editor is null)
        {
            _editor = new Editor.EditorWindow();
            _editor.Closed += (_, _) => _editor = null;
            _editor.Show();
        }
        if (_editor.WindowState == WindowState.Minimized) _editor.WindowState = WindowState.Normal;
        _editor.Activate();
    }

    public async void RefreshConfig()
    {
        try
        {
            await Task.Run(Link.RefreshConfig);
        }
        catch (DeckException ex)
        {
            Log.Add($"No se pudo releer la configuración: {ex.Message}");
        }
    }

    public void Quit()
    {
        if (_editor is not null)
        {
            // El editor pregunta si hay cambios sin guardar; si el usuario cancela, no se sale.
            _editor.Close();
            if (_editor is not null) return;
        }
        Exiting = true;
        _window?.Close();
        _tray?.Dispose();
        Link.Dispose();
        Runner.Dispose();
        Shutdown();
    }

    protected override void OnExit(ExitEventArgs e)
    {
        _showSignal?.Dispose();
        _single?.Dispose();
        base.OnExit(e);
    }
}
