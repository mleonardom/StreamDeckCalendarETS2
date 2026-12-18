using System.Collections.ObjectModel;
using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Windows.Media;

namespace StreamDeckApp.Editor;

public enum ActionKind { Default, None, Hotkey, Media, Page, Mqtt, Launch, Text }

/// <summary>Una acción de tecla o de encoder (docs/protocolo-usb.md, «Acciones»).</summary>
public sealed class ActionModel : Observable
{
    ActionKind _kind = ActionKind.None;
    string _keys = "", _media = "playpause", _page = "next", _payload = "", _path = "", _args = "", _text = "";

    public ActionKind Kind { get => _kind; set => Set(ref _kind, value); }
    public string Keys { get => _keys; set => Set(ref _keys, value ?? ""); }
    // Media y Page ignoran null: un ComboBox enlazado lo escribe al cambiarle la lista.
    public string Media { get => _media; set { if (value is not null) Set(ref _media, value); } }
    /// <summary>"next", "prev", "home" o el índice (desde 0) como texto.</summary>
    public string Page { get => _page; set { if (value is not null) Set(ref _page, value); } }
    public string Payload { get => _payload; set => Set(ref _payload, value ?? ""); }
    public string Path { get => _path; set => Set(ref _path, value ?? ""); }
    /// <summary>Argumentos en una línea, como en la consola; se guardan como lista.</summary>
    public string Args { get => _args; set => Set(ref _args, value ?? ""); }
    public string Text { get => _text; set => Set(ref _text, value ?? ""); }

    /// <summary>Resumen de una línea para la rejilla y los encoders.</summary>
    public string Summary => Kind switch
    {
        ActionKind.Default => "por defecto",
        ActionKind.None => "nada",
        ActionKind.Hotkey => Names.PrettyHotkey(Keys),
        ActionKind.Media => Names.MediaLabel(Media),
        ActionKind.Page => Page switch
        {
            "next" => "página siguiente",
            "prev" => "página anterior",
            "home" => "página de inicio",
            var p => int.TryParse(p, out int i) ? $"ir a la página {i + 1}" : p,
        },
        ActionKind.Mqtt => $"MQTT «{Payload}»",
        ActionKind.Launch => "abrir " + LaunchName(Path),
        ActionKind.Text => $"escribir «{Text.Replace("\n", "⏎")}»",
        _ => "",
    };

    static string LaunchName(string path)
    {
        path = path.Trim().Trim('"');
        if (Uri.TryCreate(path, UriKind.Absolute, out var u) && u.Scheme is "http" or "https") return u.Host;
        // shell:AppsFolder\Microsoft.WindowsCalculator_8wekyb3d8bbwe!App -> «Microsoft.WindowsCalculator»
        const string apps = @"shell:AppsFolder\";
        if (path.StartsWith(apps, StringComparison.OrdinalIgnoreCase))
        {
            var id = path[apps.Length..];
            int cut = id.IndexOfAny(['_', '!']);
            return "la app " + (cut > 0 ? id[..cut] : System.IO.Path.GetFileName(id));
        }
        var name = System.IO.Path.GetFileName(path.TrimEnd('/', '\\'));
        return name.Length > 0 ? name : path;
    }

    protected override void OnChanged(string? name)
    {
        if (name != nameof(Summary)) Notify(nameof(Summary));
    }

    public ActionModel Clone() => new()
    {
        _kind = _kind, _keys = _keys, _media = _media, _page = _page,
        _payload = _payload, _path = _path, _args = _args, _text = _text,
    };

    public void CopyFrom(ActionModel a)
    {
        Kind = a.Kind; Keys = a.Keys; Media = a.Media; Page = a.Page;
        Payload = a.Payload; Path = a.Path; Args = a.Args; Text = a.Text;
    }

    // ------------------------------------------------------------------ JSON

    public static ActionModel FromJson(JsonNode? n, bool encoderSlot)
    {
        var a = new ActionModel();
        if (n is not JsonObject o)
        {
            a._kind = encoderSlot ? ActionKind.Default : ActionKind.None;
            return a;
        }
        a._kind = Str(o["type"]) switch
        {
            "hotkey" => ActionKind.Hotkey,
            "media" => ActionKind.Media,
            "page" => ActionKind.Page,
            "mqtt" => ActionKind.Mqtt,
            "launch" => ActionKind.Launch,
            "text" => ActionKind.Text,
            _ => ActionKind.None,
        };
        a._keys = Str(o["keys"]);
        if (o["key"] is not null) a._media = Str(o["key"]);
        if (o["page"] is not null) a._page = Str(o["page"]);
        a._payload = Str(o["payload"]);
        a._path = Str(o["path"]);
        a._args = o["args"] switch
        {
            JsonArray arr => CommandLine.Join(arr.Select(Str)),
            JsonValue v => Str(v),
            _ => "",
        };
        a._text = Str(o["text"]);
        return a;
    }

    /// <summary>null = no escribir nada (hueco en una tecla, o valor por defecto en un encoder).</summary>
    public JsonObject? ToJson()
    {
        switch (Kind)
        {
            case ActionKind.Default: return null;
            case ActionKind.None: return new JsonObject { ["type"] = "none" };
            case ActionKind.Hotkey: return new JsonObject { ["type"] = "hotkey", ["keys"] = Keys.Trim().ToLowerInvariant() };
            case ActionKind.Media: return new JsonObject { ["type"] = "media", ["key"] = Media };
            case ActionKind.Page:
                return new JsonObject
                {
                    ["type"] = "page",
                    ["page"] = int.TryParse(Page, out int i) ? JsonValue.Create(i) : JsonValue.Create(Page),
                };
            case ActionKind.Mqtt: return new JsonObject { ["type"] = "mqtt", ["payload"] = Payload };
            case ActionKind.Launch:
                var o = new JsonObject { ["type"] = "launch", ["path"] = Path.Trim().Trim('"') };
                var args = CommandLine.Split(Args);
                if (args.Count > 0) o["args"] = new JsonArray([.. args.Select(s => (JsonNode)JsonValue.Create(s)!)]);
                return o;
            case ActionKind.Text: return new JsonObject { ["type"] = "text", ["text"] = Text.Replace("\r\n", "\n") };
            default: return null;
        }
    }

    /// <summary>Problemas que harían que la placa rechace la configuración (o que la tecla no haga nada).</summary>
    public string? Check(int pageCount)
    {
        switch (Kind)
        {
            case ActionKind.Hotkey: return Names.CheckHotkey(Keys);
            case ActionKind.Media: return Names.IsMedia(Media) ? null : $"tecla multimedia «{Media}» desconocida";
            case ActionKind.Page:
                if (Page is "next" or "prev" or "home") return null;
                return int.TryParse(Page, out int i) && i >= 0 && i < pageCount ? null : "la página de destino no existe";
            case ActionKind.Mqtt:
                if (Payload.Length == 0) return "falta el mensaje MQTT";
                return Encoding.UTF8.GetByteCount(Payload) > 47 ? "el mensaje MQTT pasa de 47 bytes" : null;
            case ActionKind.Launch: return Path.Trim().Length == 0 ? "falta el programa, documento o URL" : null;
            case ActionKind.Text: return Text.Length == 0 ? "falta el texto" : null;
            default: return null;
        }
    }

    internal static string Str(JsonNode? n) => n switch
    {
        null => "",
        JsonValue v when v.TryGetValue(out string? s) => s,
        _ => n.ToString(),
    };
}

/// <summary>Una tecla de la rejilla.</summary>
public sealed class KeyModel : Observable
{
    /// <summary>Lo pone el editor: nombre de icono → imagen (o null si no está).</summary>
    public static Func<string, ImageSource?>? IconResolver { get; set; }

    public const string DefaultColor = "#5A6573";   // 0x5B2E del firmware

    string _label = "", _hint = "", _icon = "";
    string? _color;

    public KeyModel() => Action.PropertyChanged += ActionChanged;

    public string Label { get => _label; set => Set(ref _label, value ?? ""); }
    public string Hint { get => _hint; set => Set(ref _hint, value ?? ""); }
    public string Icon { get => _icon; set => Set(ref _icon, value ?? ""); }
    /// <summary>#RRGGBB o null (el gris por defecto del firmware).</summary>
    public string? Color { get => _color; set => Set(ref _color, string.IsNullOrWhiteSpace(value) ? null : value.Trim().ToUpperInvariant()); }

    /// <summary>Siempre el mismo objeto (se cambia con CopyFrom): el panel de propiedades no pierde el enlace.</summary>
    public ActionModel Action { get; } = new();

    void ActionChanged(object? s, System.ComponentModel.PropertyChangedEventArgs e)
    {
        Notify(nameof(IsEmpty));
        Notify(nameof(ToolTip));
    }

    public bool IsEmpty => Label.Length == 0 && Hint.Length == 0 && Icon.Length == 0 && Action.Kind == ActionKind.None;
    public bool HasIcon => IconImage is not null;
    public ImageSource? IconImage => Icon.Length > 0 ? IconResolver?.Invoke(Icon) : null;
    Brush? _background;
    public Brush Background => _background ??= MakeBrush(Color ?? DefaultColor);

    static Brush MakeBrush(string hex)
    {
        var b = new SolidColorBrush(ParseColor(hex));
        b.Freeze();
        return b;
    }
    public string ToolTip => IsEmpty ? "Hueco" : Action.Summary;

    /// <summary>La imagen de un icono cambió (importado de nuevo con el mismo nombre).</summary>
    public void RefreshIcon()
    {
        Notify(nameof(IconImage));
        Notify(nameof(HasIcon));
    }

    protected override void OnChanged(string? name)
    {
        switch (name)
        {
            case nameof(Icon): RefreshIcon(); break;
            case nameof(Color): _background = null; Notify(nameof(Background)); break;
        }
        Notify(nameof(IsEmpty));
        Notify(nameof(ToolTip));
    }

    public static System.Windows.Media.Color ParseColor(string hex)
    {
        try { return (System.Windows.Media.Color)ColorConverter.ConvertFromString(hex); }
        catch { return Colors.Gray; }
    }

    public static bool IsValidColor(string? hex) =>
        hex is { Length: 7 } && hex[0] == '#' && hex.Skip(1).All(Uri.IsHexDigit);

    public void CopyFrom(KeyModel k)
    {
        Label = k.Label;
        Hint = k.Hint;
        Icon = k.Icon;
        Color = k.Color;
        Action.CopyFrom(k.Action);
    }

    public void Clear()
    {
        Label = Hint = Icon = "";
        Color = null;
        Action.CopyFrom(new ActionModel());
    }

    public KeyModel Clone()
    {
        var k = new KeyModel();
        var was = Loading;
        Loading = true;
        k.CopyFrom(this);
        Loading = was;
        return k;
    }

    public static KeyModel FromJson(JsonNode? n)
    {
        var k = new KeyModel();
        if (n is not JsonObject o) return k;
        k._label = ActionModel.Str(o["label"]);
        k._hint = ActionModel.Str(o["hint"]);
        k._icon = ActionModel.Str(o["icon"]);
        var c = ActionModel.Str(o["color"]);
        k._color = IsValidColor(c) ? c.ToUpperInvariant() : null;
        k.Action.CopyFrom(ActionModel.FromJson(o["action"], encoderSlot: false));
        return k;
    }

    public JsonNode? ToJson()
    {
        if (IsEmpty) return null;
        var o = new JsonObject();
        if (Label.Length > 0) o["label"] = Label;
        if (Hint.Length > 0) o["hint"] = Hint;
        if (Icon.Length > 0) o["icon"] = Icon;
        if (Color is not null) o["color"] = Color;
        if (Action.ToJson() is { } a && Action.Kind != ActionKind.None) o["action"] = a;
        return o;
    }
}

/// <summary>Una entrada de un encoder (izquierda, derecha o pulsar) de una página.</summary>
public sealed class EncoderSlot(int encoder, int input, ActionModel action) : Observable
{
    static readonly string[] InputNames = ["Girar a la izquierda", "Girar a la derecha", "Pulsar"];
    static readonly string[][] Defaults =
    [
        ["bajar volumen", "subir volumen", "silencio"],
        ["página anterior", "página siguiente", "página de inicio"],
    ];

    public int Encoder { get; } = encoder;
    public int Input { get; } = input;
    public string InputName => InputNames[Input];
    public string DefaultText => Defaults[Encoder][Input];

    /// <summary>Siempre el mismo objeto: se cambia con CopyFrom, así la rejilla no pierde el enlace.</summary>
    public ActionModel Action { get; } = action;

    public string Summary => Action.Kind == ActionKind.Default ? $"Por defecto ({DefaultText})" : Action.Summary;

    public void Refresh() => Notify(nameof(Summary));
}

public sealed class PageModel : Observable
{
    string _name = "";

    public PageModel()
    {
        for (int i = 0; i < DeckModel.KeysPerPage; i++) Keys.Add(new KeyModel());
        for (int e = 0; e < 2; e++)
            for (int i = 0; i < 3; i++)
                AddSlot(new EncoderSlot(e, i, new ActionModel { Kind = ActionKind.Default }));
        Encoder1 = [Encoders[0], Encoders[1], Encoders[2]];
        Encoder2 = [Encoders[3], Encoders[4], Encoders[5]];
    }

    int _number;

    public string Name { get => _name; set => Set(ref _name, value ?? ""); }
    /// <summary>Posición (desde 1) para mostrarla; la mantiene DeckModel.</summary>
    public int Number { get => _number; set { _number = value; Notify(nameof(Number)); } }
    public IReadOnlyList<EncoderSlot> Encoder1 { get; }
    public IReadOnlyList<EncoderSlot> Encoder2 { get; }
    public ObservableCollection<KeyModel> Keys { get; } = [];
    /// <summary>6 entradas: encoder 1 (izq, der, pulsar) y encoder 2 (izq, der, pulsar).</summary>
    public ObservableCollection<EncoderSlot> Encoders { get; } = [];

    void AddSlot(EncoderSlot s)
    {
        s.Action.PropertyChanged += (_, _) => s.Refresh();
        Encoders.Add(s);
    }

    public IEnumerable<ActionModel> AllActions() => Keys.Select(k => k.Action).Concat(Encoders.Select(s => s.Action));

    public PageModel Clone()
    {
        var was = Loading;
        Loading = true;
        var p = new PageModel { Name = Name };
        for (int i = 0; i < DeckModel.KeysPerPage; i++) p.Keys[i].CopyFrom(Keys[i]);
        for (int i = 0; i < Encoders.Count; i++) p.Encoders[i].Action.CopyFrom(Encoders[i].Action);
        Loading = was;
        return p;
    }

    public static PageModel FromJson(JsonNode? n)
    {
        var p = new PageModel();
        if (n is not JsonObject o) return p;
        p._name = ActionModel.Str(o["name"]);
        if (o["keys"] is JsonArray keys)
            for (int i = 0; i < Math.Min(keys.Count, DeckModel.KeysPerPage); i++)
                p.Keys[i] = KeyModel.FromJson(keys[i]);
        if (o["encoders"] is JsonArray encs)
            for (int e = 0; e < Math.Min(encs.Count, 2); e++)
                for (int i = 0; i < 3; i++)
                {
                    var src = ActionModel.FromJson(encs[e]?[Protocol.Proto.EncoderInputs[i]], encoderSlot: true);
                    // Una clave presente pero sin acción ({} o null) es «nada» en el firmware.
                    if (encs[e] is JsonObject eo && eo.ContainsKey(Protocol.Proto.EncoderInputs[i]) && src.Kind == ActionKind.Default)
                        src.Kind = ActionKind.None;
                    p.Encoders[e * 3 + i].Action.CopyFrom(src);
                }
        return p;
    }

    public JsonObject ToJson()
    {
        var keys = new JsonArray();
        foreach (var k in Keys) keys.Add(k.ToJson());
        // Quitar los huecos del final: más corto y la placa los trata igual.
        while (keys.Count > 0 && keys[^1] is null) keys.RemoveAt(keys.Count - 1);
        var o = new JsonObject { ["name"] = Name, ["keys"] = keys };

        var encs = new JsonArray();
        for (int e = 0; e < 2; e++)
        {
            var eo = new JsonObject();
            for (int i = 0; i < 3; i++)
                if (Encoders[e * 3 + i].Action.ToJson() is { } a)
                    eo[Protocol.Proto.EncoderInputs[i]] = a;
            encs.Add(eo);
        }
        while (encs.Count > 0 && encs[^1] is JsonObject { Count: 0 }) encs.RemoveAt(encs.Count - 1);
        if (encs.Count > 0) o["encoders"] = encs;
        return o;
    }
}

public sealed class DeckModel
{
    public const int KeysPerPage = 15;
    public const int MaxPages = 32;
    public const int MaxLabelBytes = 23;

    public ObservableCollection<PageModel> Pages { get; } = [];

    public static DeckModel Parse(string json)
    {
        var root = JsonNode.Parse(json, documentOptions: new JsonDocumentOptions
        {
            CommentHandling = JsonCommentHandling.Skip,
            AllowTrailingCommas = true,
        });
        var was = Observable.Loading;
        Observable.Loading = true;
        try
        {
            var d = new DeckModel();
            if (root?["pages"] is JsonArray pages)
                foreach (var p in pages) d.Pages.Add(PageModel.FromJson(p));
            if (d.Pages.Count == 0) d.Pages.Add(new PageModel { Name = "Inicio" });
            d.Renumber();
            return d;
        }
        finally { Observable.Loading = was; }
    }

    static readonly JsonSerializerOptions WriteOptions = new()
    {
        WriteIndented = true,
        // Tildes y eñes tal cual, no como ñ.
        Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping,
    };

    public string ToJson()
    {
        var pages = new JsonArray();
        foreach (var p in Pages) pages.Add(p.ToJson());
        return new JsonObject { ["pages"] = pages }.ToJsonString(WriteOptions);
    }

    public IEnumerable<string> UsedIcons() =>
        Pages.SelectMany(p => p.Keys).Select(k => k.Icon).Where(i => i.Length > 0).Distinct();

    /// <summary>Lista de problemas; vacía si la placa la aceptará.</summary>
    public List<string> Validate(Func<string, bool> iconExists)
    {
        var errors = new List<string>();
        if (Pages.Count > MaxPages) errors.Add($"{Pages.Count} páginas (máximo {MaxPages})");
        for (int p = 0; p < Pages.Count; p++)
        {
            var page = Pages[p];
            string where = $"Página {p + 1} «{page.Name}»";
            if (Bytes(page.Name) > MaxLabelBytes) errors.Add($"{where}: el nombre pasa de {MaxLabelBytes} bytes");
            for (int k = 0; k < KeysPerPage; k++)
            {
                var key = page.Keys[k];
                if (key.IsEmpty) continue;
                string kw = $"{where}, tecla {k + 1}";
                if (Bytes(key.Label) > MaxLabelBytes) errors.Add($"{kw}: el rótulo pasa de {MaxLabelBytes} bytes");
                if (Bytes(key.Hint) > MaxLabelBytes) errors.Add($"{kw}: la segunda línea pasa de {MaxLabelBytes} bytes");
                if (key.Icon.Length > 0 && !iconExists(key.Icon)) errors.Add($"{kw}: falta el icono «{key.Icon}»");
                if (key.Action.Check(Pages.Count) is { } why) errors.Add($"{kw}: {why}");
            }
            foreach (var s in page.Encoders)
                if (s.Action.Check(Pages.Count) is { } why)
                    errors.Add($"{where}, encoder {s.Encoder + 1} ({s.InputName.ToLowerInvariant()}): {why}");
        }
        return errors;
    }

    static int Bytes(string s) => Encoding.UTF8.GetByteCount(s);

    // ------------------------------------------------------------------ páginas

    /// <summary>Mueve una página y corrige los saltos «ir a la página N» para que sigan apuntando a la misma.</summary>
    public void MovePage(int from, int to)
    {
        if (from == to || to < 0 || to >= Pages.Count) return;
        var map = Enumerable.Range(0, Pages.Count).ToList();
        map.RemoveAt(from);
        map.Insert(to, from);
        // map[nuevo] = viejo → hace falta viejo → nuevo
        var oldToNew = new int[Pages.Count];
        for (int n = 0; n < map.Count; n++) oldToNew[map[n]] = n;
        Pages.Move(from, to);
        Remap(i => oldToNew[i]);
    }

    /// <summary>Quita una página. Los saltos a ella pasan a la de inicio.</summary>
    public void RemovePage(int index)
    {
        Pages.RemoveAt(index);
        Remap(i => i == index ? -1 : i > index ? i - 1 : i);
    }

    public void InsertPage(int index, PageModel page)
    {
        Pages.Insert(index, page);
        Remap(i => i >= index ? i + 1 : i);
    }

    public void Renumber()
    {
        for (int i = 0; i < Pages.Count; i++) Pages[i].Number = i + 1;
    }

    void Remap(Func<int, int> map)
    {
        Renumber();
        foreach (var a in Pages.SelectMany(p => p.AllActions()))
            if (a.Kind == ActionKind.Page && int.TryParse(a.Page, out int i))
            {
                int n = map(i);
                a.Page = n < 0 ? "home" : n.ToString();
            }
    }
}

/// <summary>Partir y unir argumentos de línea de órdenes (comillas dobles para los que llevan espacios).</summary>
public static class CommandLine
{
    public static List<string> Split(string line)
    {
        var list = new List<string>();
        var cur = new StringBuilder();
        bool quoted = false, any = false;
        foreach (char c in line)
        {
            if (c == '"') { quoted = !quoted; any = true; }
            else if (char.IsWhiteSpace(c) && !quoted)
            {
                if (any) list.Add(cur.ToString());
                cur.Clear();
                any = false;
            }
            else { cur.Append(c); any = true; }
        }
        if (any) list.Add(cur.ToString());
        return list;
    }

    public static string Join(IEnumerable<string> args) =>
        string.Join(' ', args.Select(a => a.Length == 0 || a.Any(char.IsWhiteSpace) ? $"\"{a}\"" : a));
}
