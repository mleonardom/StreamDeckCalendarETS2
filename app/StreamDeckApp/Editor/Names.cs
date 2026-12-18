using System.Runtime.InteropServices;
using System.Windows.Input;

namespace StreamDeckApp.Editor;

/// <summary>
/// Nombres de teclas, multimedia y modificadores tal como los entiende el firmware
/// (firmware/src/deck/DeckConfig.cpp). Validar aquí evita que la placa rechace la configuración.
/// </summary>
public static class Names
{
    static readonly HashSet<string> Mods = new(StringComparer.OrdinalIgnoreCase)
        { "ctrl", "control", "shift", "mayus", "alt", "win", "gui", "meta" };

    static readonly HashSet<string> NamedKeys = new(StringComparer.OrdinalIgnoreCase)
    {
        "enter", "esc", "escape", "backspace", "tab", "space", "minus", "equal", "prtsc", "printscreen",
        "scrolllock", "pause", "insert", "ins", "home", "pgup", "delete", "del", "end", "pgdn",
        "right", "left", "down", "up", "capslock", "menu", "period", "comma", "plus", "slash",
    };

    const string Punct = "-=[]\\;'`,./";

    public static readonly (string Name, string Label)[] Media =
    [
        ("playpause", "Reproducir / pausa"),
        ("next", "Pista siguiente"),
        ("prev", "Pista anterior"),
        ("stop", "Detener"),
        ("mute", "Silencio"),
        ("volup", "Subir volumen"),
        ("voldown", "Bajar volumen"),
        ("calculator", "Calculadora"),
        ("browser", "Navegador"),
        ("mail", "Correo"),
        ("mycomputer", "Este equipo"),
    ];

    public static bool IsMedia(string? name) => Media.Any(m => m.Name.Equals(name, StringComparison.OrdinalIgnoreCase))
        || string.Equals(name, "previous", StringComparison.OrdinalIgnoreCase);

    public static string MediaLabel(string? name) =>
        Media.FirstOrDefault(m => m.Name.Equals(name, StringComparison.OrdinalIgnoreCase)).Label ?? name ?? "";

    static bool IsKey(string s)
    {
        if (s.Length == 1)
        {
            char c = char.ToLowerInvariant(s[0]);
            return c is >= 'a' and <= 'z' or >= '0' and <= '9' || Punct.Contains(c);
        }
        if (s.Length <= 3 && (s[0] is 'f' or 'F') && int.TryParse(s[1..], out int n))
            return n is >= 1 and <= 24;
        if (s.Length > 2 && s.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
            return int.TryParse(s[2..], System.Globalization.NumberStyles.HexNumber, null, out int code) && code is > 0 and < 0xE0;
        return NamedKeys.Contains(s);
    }

    /// <summary>null si vale; si no, el motivo.</summary>
    public static string? CheckHotkey(string? text)
    {
        if (string.IsNullOrWhiteSpace(text)) return "falta la combinación";
        if (System.Text.Encoding.UTF8.GetByteCount(text) > 47) return "demasiado larga";
        bool any = false, key = false;
        foreach (var raw in text.Split('+'))
        {
            var tok = raw.TrimStart(' ');
            if (tok.Length == 0) return $"«{text}»: sobra un «+»";
            if (Mods.Contains(tok)) { any = true; continue; }
            if (key) return $"«{tok}»: solo puede haber una tecla además de los modificadores";
            if (!IsKey(tok)) return $"«{tok}» no es una tecla conocida";
            key = any = true;
        }
        return any ? null : "falta la combinación";
    }

    /// <summary>Texto legible de una combinación: "ctrl+shift+esc" → "Ctrl+Mayús+Esc".</summary>
    public static string PrettyHotkey(string? keys)
    {
        if (string.IsNullOrWhiteSpace(keys)) return "";
        return string.Join("+", keys.Split('+').Select(t => t.Trim().ToLowerInvariant() switch
        {
            "ctrl" or "control" => "Ctrl",
            "shift" or "mayus" => "Mayús",
            "alt" => "Alt",
            "win" or "gui" or "meta" => "Win",
            "esc" or "escape" => "Esc",
            "pgup" => "RePág",
            "pgdn" => "AvPág",
            "delete" or "del" => "Supr",
            "insert" or "ins" => "Insert",
            "backspace" => "Retroceso",
            "enter" => "Intro",
            "space" => "Espacio",
            "prtsc" or "printscreen" => "ImprPant",
            var s when s.Length == 1 => s.ToUpperInvariant(),
            var s when s.StartsWith('f') && s.Length <= 3 => s.ToUpperInvariant(),
            "" => "",
            var s => char.ToUpperInvariant(s[0]) + s[1..],
        }));
    }

    // ------------------------------------------------------------------ captura

    [DllImport("user32.dll")]
    static extern uint MapVirtualKey(uint code, uint mapType);
    const uint MapvkVkToVsc = 0;

    /// <summary>
    /// Nombre de firmware de una tecla pulsada. Letras, dígitos y signos van por POSICIÓN (código de
    /// exploración, teclado US), igual que los manda la placa: la «ñ» es «;» y la tecla «&lt;&gt;» es 0x64.
    /// </summary>
    public static string? KeyName(Key key)
    {
        switch (key)
        {
            case >= Key.F1 and <= Key.F24: return "f" + (key - Key.F1 + 1);
            case Key.Enter: return "enter";
            case Key.Escape: return "esc";
            case Key.Tab: return "tab";
            case Key.Space: return "space";
            case Key.Back: return "backspace";
            case Key.Delete: return "delete";
            case Key.Insert: return "insert";
            case Key.Home: return "home";
            case Key.End: return "end";
            case Key.PageUp: return "pgup";
            case Key.PageDown: return "pgdn";
            case Key.Up: return "up";
            case Key.Down: return "down";
            case Key.Left: return "left";
            case Key.Right: return "right";
            case Key.PrintScreen: return "prtsc";
            case Key.Pause: return "pause";
            case Key.CapsLock: return "capslock";
            case Key.Scroll: return "scrolllock";
            case Key.Apps: return "menu";
            case >= Key.NumPad0 and <= Key.NumPad9: return ((char)('0' + (key - Key.NumPad0))).ToString();
        }
        uint vk = (uint)KeyInterop.VirtualKeyFromKey(key);
        uint sc = MapVirtualKey(vk, MapvkVkToVsc);
        return sc switch
        {
            >= 0x02 and <= 0x0A => ((char)('1' + sc - 0x02)).ToString(),
            0x0B => "0",
            0x0C => "-", 0x0D => "=",
            >= 0x10 and <= 0x19 => "qwertyuiop"[(int)sc - 0x10].ToString(),
            0x1A => "[", 0x1B => "]",
            >= 0x1E and <= 0x26 => "asdfghjkl"[(int)sc - 0x1E].ToString(),
            0x27 => ";", 0x28 => "'", 0x29 => "`", 0x2B => "\\",
            >= 0x2C and <= 0x32 => "zxcvbnm"[(int)sc - 0x2C].ToString(),
            0x33 => ",", 0x34 => ".", 0x35 => "/",
            0x56 => "0x64",   // tecla ISO «<>» del teclado español
            _ => null,
        };
    }

    /// <summary>Nombre de firmware del modificador, o null si la tecla no lo es.</summary>
    public static string? ModifierName(Key k) => k switch
    {
        Key.LeftCtrl or Key.RightCtrl => "ctrl",
        Key.LeftShift or Key.RightShift => "shift",
        Key.LeftAlt or Key.RightAlt => "alt",
        Key.LWin or Key.RWin => "win",
        _ => null,
    };

    public static bool IsModifier(Key k) => k is Key.LeftCtrl or Key.RightCtrl or Key.LeftShift or Key.RightShift
        or Key.LeftAlt or Key.RightAlt or Key.LWin or Key.RWin or Key.System;
}
