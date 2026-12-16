using System.Collections.ObjectModel;
using System.Windows;

namespace StreamDeckApp.Shell;

/// <summary>Registro en memoria que muestra la ventana. Se puede escribir desde cualquier hilo.</summary>
public sealed class AppLog
{
    const int MaxLines = 500;

    public ObservableCollection<string> Lines { get; } = [];

    public void Add(string line)
    {
        var text = $"{DateTime.Now:HH:mm:ss}  {line}";
        var d = Application.Current?.Dispatcher;
        if (d is null) return;
        d.BeginInvoke(() =>
        {
            Lines.Add(text);
            while (Lines.Count > MaxLines) Lines.RemoveAt(0);
        });
    }
}
