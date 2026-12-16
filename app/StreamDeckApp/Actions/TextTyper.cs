using System.Runtime.InteropServices;

namespace StreamDeckApp.Actions;

/// <summary>
/// Escribe texto con SendInput en modo Unicode, que no depende de la distribución del teclado.
/// Un carácter cada vez con ~10 ms de pausa: de golpe, el Bloc de notas de Windows 11 pierde caracteres.
/// \n y \t van como las teclas Intro y Tab (en modo Unicode muchas aplicaciones los ignoran).
/// </summary>
public static class TextTyper
{
    const uint InputKeyboard = 1;
    const uint KeyeventfKeyup = 0x0002;
    const uint KeyeventfUnicode = 0x0004;
    const ushort VkReturn = 0x0D, VkTab = 0x09;

    [StructLayout(LayoutKind.Sequential)]
    struct KeybdInput
    {
        public ushort wVk;
        public ushort wScan;
        public uint dwFlags;
        public uint time;
        public IntPtr dwExtraInfo;
    }

    [StructLayout(LayoutKind.Sequential)]
    struct MouseInput
    {
        public int dx, dy;
        public uint mouseData, dwFlags, time;
        public IntPtr dwExtraInfo;
    }

    [StructLayout(LayoutKind.Explicit)]
    struct InputUnion
    {
        [FieldOffset(0)] public MouseInput mi;   // el mayor del union: fija el tamaño
        [FieldOffset(0)] public KeybdInput ki;
    }

    [StructLayout(LayoutKind.Sequential)]
    struct Input
    {
        public uint type;
        public InputUnion u;
    }

    [DllImport("user32.dll", SetLastError = true)]
    static extern uint SendInput(uint nInputs, Input[] pInputs, int cbSize);

    public static void Type(string text)
    {
        foreach (char c in text.Replace("\r\n", "\n"))
        {
            if (c is '\n' or '\t')
            {
                var vk = c == '\n' ? VkReturn : VkTab;
                Send(vk, 0, 0);
                Send(vk, 0, KeyeventfKeyup);
            }
            else
            {
                // Los caracteres fuera del BMP llegan como dos unidades UTF-16; se mandan tal cual.
                Send(0, c, KeyeventfUnicode);
                Send(0, c, KeyeventfUnicode | KeyeventfKeyup);
            }
            Thread.Sleep(10);
        }
    }

    static void Send(ushort vk, ushort scan, uint flags)
    {
        var input = new Input[1];
        input[0].type = InputKeyboard;
        input[0].u.ki = new KeybdInput { wVk = vk, wScan = scan, dwFlags = flags };
        SendInput(1, input, Marshal.SizeOf<Input>());
    }
}
