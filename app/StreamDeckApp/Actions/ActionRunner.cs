using System.ComponentModel;
using System.Diagnostics;
using System.Text.Json.Nodes;
using System.Threading.Channels;
using StreamDeckApp.Protocol;

namespace StreamDeckApp.Actions;

/// <summary>
/// Ejecuta las acciones que le tocan a la app (launch y text). Las demás ya las hizo la placa.
/// Van en cola y de una en una: escribir texto tarda, y dos textos no deben mezclarse.
/// </summary>
public sealed class ActionRunner : IDisposable
{
    readonly Channel<JsonNode> _queue = Channel.CreateUnbounded<JsonNode>(new UnboundedChannelOptions { SingleReader = true });
    readonly Task _worker;

    public event Action<string>? Log;

    public ActionRunner() => _worker = Task.Run(Work);

    /// <summary>Busca en la copia de deck.json la acción de un aviso y, si es launch/text, la pone en cola.</summary>
    public void Handle(DeckEvent ev, JsonNode? config)
    {
        var type = Proto.ActionTypeName(ev.ActionType);
        if (type is not ("launch" or "text")) return;
        var action = Lookup(ev, config);
        if (action is null)
        {
            Log?.Invoke("  !! no tengo esa acción en mi copia de deck.json (¿configuración cambiada? usa «Releer configuración»)");
            return;
        }
        _queue.Writer.TryWrite(action);
    }

    public static JsonNode? Lookup(DeckEvent ev, JsonNode? config)
    {
        try
        {
            var page = config?["pages"]?[ev.Page];
            return ev.Kind == DeckEventKind.Key
                ? page?["keys"]?[ev.Index]?["action"]
                : page?["encoders"]?[ev.Index]?[Proto.EncoderInputs[ev.Input]];
        }
        catch (Exception e) when (e is ArgumentOutOfRangeException or IndexOutOfRangeException or InvalidOperationException)
        {
            return null;
        }
    }

    async Task Work()
    {
        await foreach (var action in _queue.Reader.ReadAllAsync())
        {
            try { Run(action); }
            catch (Exception e) { Log?.Invoke($"  !! {e.Message}"); }
        }
    }

    void Run(JsonNode action)
    {
        var type = Str(action["type"]);
        if (type == "launch")
        {
            var path = Str(action["path"]);
            if (path.Length == 0) { Log?.Invoke("  !! launch sin «path»"); return; }
            var psi = new ProcessStartInfo(path) { UseShellExecute = true };
            switch (action["args"])
            {
                case JsonArray list:
                    foreach (var a in list) psi.ArgumentList.Add(Str(a));
                    break;
                case JsonValue one:
                    psi.Arguments = Str(one);
                    break;
            }
            Log?.Invoke($"  → abrir {path}{(psi.ArgumentList.Count > 0 ? " " + string.Join(' ', psi.ArgumentList) : psi.Arguments.Length > 0 ? " " + psi.Arguments : "")}");
            try { Process.Start(psi)?.Dispose(); }
            catch (Win32Exception e) { Log?.Invoke($"  !! no se pudo abrir: {e.Message}"); }
        }
        else if (type == "text")
        {
            var text = Str(action["text"]);
            Log?.Invoke($"  → escribir «{text.Replace("\n", "⏎").Replace("\t", "⇥")}»");
            TextTyper.Type(text);
        }
    }

    static string Str(JsonNode? n) => n is JsonValue v && v.TryGetValue(out string? s) ? s : n?.ToString() ?? "";

    public void Dispose()
    {
        _queue.Writer.TryComplete();
        _worker.Wait(1000);
    }
}
