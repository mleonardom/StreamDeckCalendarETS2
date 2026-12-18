using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Windows.Input;

namespace StreamDeckApp.Editor;

/// <summary>
/// Gancho de teclado de bajo nivel para capturar atajos. Sin él, Windows se queda las combinaciones
/// suyas antes de que lleguen a la ventana: Win+Mayús+S abre el recorte, Win+E el explorador, etc.
/// El gancho las ve ANTES y las retiene, así que Windows no hace nada con ellas.
///
/// Solo retiene mientras <c>active()</c> es cierto (la ventana activa y el cuadro de captura con el
/// foco): si no, todo pasa. Una tecla que ya estaba pulsada al empezar suelta normalmente, para que
/// Windows no la crea atascada. Las pulsaciones inyectadas (SendInput, p. ej. la acción «text») pasan.
/// Lo que no se puede retener: Ctrl+Alt+Supr y Win+L, que el sistema atiende antes que cualquier gancho.
/// </summary>
sealed class KeyCapture : IDisposable
{
    readonly Func<Key, bool, bool> _onKey;   // (tecla, pulsada) -> retenerla
    readonly Func<bool> _active;
    readonly HookProc _proc;                 // referencia viva: si el GC la recoge, el gancho revienta
    readonly HashSet<uint> _swallowed = new();
    IntPtr _hook;

    KeyCapture(Func<Key, bool, bool> onKey, Func<bool> active)
    {
        _onKey = onKey;
        _active = active;
        _proc = Callback;
        using var module = Process.GetCurrentProcess().MainModule;
        _hook = SetWindowsHookEx(WhKeyboardLl, _proc, GetModuleHandle(module?.ModuleName), 0);
        if (_hook == IntPtr.Zero) throw new Win32Exception();
    }

    /// <summary>Instala el gancho; null si Windows lo niega (queda la captura normal de WPF).</summary>
    public static KeyCapture? TryStart(Func<Key, bool, bool> onKey, Func<bool> active)
    {
        try { return new KeyCapture(onKey, active); }
        catch (Exception ex)
        {
            App.Current.Log.Add($"No se pudo instalar el gancho de teclado: {ex.Message}");
            return null;
        }
    }

    IntPtr Callback(int nCode, IntPtr wParam, IntPtr lParam)
    {
        if (nCode >= 0)
        {
            var kb = Marshal.PtrToStructure<KbdLlHookStruct>(lParam);
            int msg = (int)wParam;
            bool down = msg is WmKeyDown or WmSysKeyDown;
            bool up = msg is WmKeyUp or WmSysKeyUp;
            bool injected = (kb.flags & LlkhfInjected) != 0;
            if ((down || up) && !injected)
            {
                if (down && _active())
                {
                    var key = KeyInterop.KeyFromVirtualKey((int)kb.vkCode);
                    if (_onKey(key, true))
                    {
                        _swallowed.Add(kb.vkCode);
                        return 1;
                    }
                }
                else if (up && _swallowed.Remove(kb.vkCode))
                {
                    // Su bajada no llegó a Windows: la subida tampoco.
                    _onKey(KeyInterop.KeyFromVirtualKey((int)kb.vkCode), false);
                    return 1;
                }
            }
        }
        return CallNextHookEx(_hook, nCode, wParam, lParam);
    }

    public void Dispose()
    {
        if (_hook != IntPtr.Zero)
        {
            UnhookWindowsHookEx(_hook);
            _hook = IntPtr.Zero;
        }
    }

    // ------------------------------------------------------------------ Win32

    const int WhKeyboardLl = 13;
    const int WmKeyDown = 0x0100, WmKeyUp = 0x0101, WmSysKeyDown = 0x0104, WmSysKeyUp = 0x0105;
    const uint LlkhfInjected = 0x10;

    delegate IntPtr HookProc(int nCode, IntPtr wParam, IntPtr lParam);

    [StructLayout(LayoutKind.Sequential)]
    struct KbdLlHookStruct
    {
        public uint vkCode;
        public uint scanCode;
        public uint flags;
        public uint time;
        public UIntPtr dwExtraInfo;
    }

    [DllImport("user32.dll", SetLastError = true)]
    static extern IntPtr SetWindowsHookEx(int idHook, HookProc lpfn, IntPtr hMod, uint dwThreadId);

    [DllImport("user32.dll", SetLastError = true)]
    static extern bool UnhookWindowsHookEx(IntPtr hhk);

    [DllImport("user32.dll")]
    static extern IntPtr CallNextHookEx(IntPtr hhk, int nCode, IntPtr wParam, IntPtr lParam);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr GetModuleHandle(string? lpModuleName);
}
