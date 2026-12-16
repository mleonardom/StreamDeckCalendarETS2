using System.ComponentModel;
using System.Runtime.CompilerServices;

namespace StreamDeckApp.Editor;

/// <summary>Base de los modelos del editor. <see cref="AnyChanged"/> sirve para saber si hay cambios sin guardar.</summary>
public abstract class Observable : INotifyPropertyChanged
{
    public event PropertyChangedEventHandler? PropertyChanged;

    /// <summary>Cualquier propiedad de cualquier modelo cambió (lo escucha la ventana del editor).</summary>
    public static event Action? AnyChanged;

    /// <summary>Mientras es true no se avisa de cambios (al cargar).</summary>
    public static bool Loading { get; set; }

    protected bool Set<T>(ref T field, T value, [CallerMemberName] string? name = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value)) return false;
        field = value;
        Notify(name);
        if (!Loading) AnyChanged?.Invoke();
        OnChanged(name);
        return true;
    }

    protected void Notify(string? name) => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));

    protected static void Touch()
    {
        if (!Loading) AnyChanged?.Invoke();
    }

    /// <summary>Para propiedades derivadas.</summary>
    protected virtual void OnChanged(string? name) { }
}
