namespace StreamDeckApp.Protocol;

/// <summary>Constantes del protocolo USB v1 (docs/protocolo-usb.md).</summary>
public static class Proto
{
    public const int Vid = 0x303A;
    public const int Pid = 0x1001;
    public const uint UsagePage = 0xFF00;
    public const byte ReportId = 6;
    public const int FrameSize = 63;
    public const int Payload = 60;
    public const int DataChunk = Payload - 4;   // FILE_DATA: u32 posición + datos
    public const byte Version = 1;

    // Órdenes de la app
    public const byte Hello = 0x01;
    public const byte FileBegin = 0x10;
    public const byte FileData = 0x11;
    public const byte FileEnd = 0x12;
    public const byte FileDelete = 0x13;
    public const byte FileList = 0x14;
    public const byte FileRead = 0x15;
    public const byte Reload = 0x20;

    // Respuestas y avisos de la placa
    public const byte Ack = 0x80;
    public const byte HelloReply = 0x81;
    public const byte ListEntry = 0x94;
    public const byte ReadData = 0x95;
    public const byte EventKey = 0xA0;
    public const byte EventEncoder = 0xA1;

    public static string StatusText(byte status) => status switch
    {
        0 => "correcto",
        1 => "petición mal formada",
        2 => "ruta no permitida o inexistente",
        3 => "error de lectura o escritura",
        4 => "el CRC o el tamaño no coinciden",
        5 => "no hay sistema de archivos",
        6 => "la configuración no es válida",
        7 => "orden desconocida",
        8 => "trozo fuera de orden",
        _ => $"estado {status}",
    };

    public static readonly string[] ActionTypes = ["none", "hotkey", "media", "page", "mqtt", "launch", "text"];
    public static readonly string[] EncoderInputs = ["left", "right", "press"];

    public static string ActionTypeName(byte t) => t < ActionTypes.Length ? ActionTypes[t] : $"tipo {t}";
}

/// <summary>Una trama ya sin el ID de informe: orden, secuencia y datos útiles.</summary>
public sealed record Frame(byte Cmd, byte Seq, byte[] Data);

/// <summary>La placa respondió con un estado distinto de 0, o no respondió.</summary>
public sealed class DeckException(string message, byte status = 0xFF) : Exception(message)
{
    public byte Status { get; } = status;
}

/// <summary>Lo que devuelve HELLO.</summary>
public sealed record DeckInfo(
    string Name, int Protocol, int Columns, int Rows, int IconSize,
    int Pages, bool FromFile, uint FsTotal, uint FsUsed);

public enum DeckEventKind { Key, Encoder }

/// <summary>Aviso 0xA0 / 0xA1. En encoders, Index es el encoder e Input 0/1/2 (izq./der./pulsar).</summary>
public sealed record DeckEvent(DeckEventKind Kind, int Page, int Index, int Input, byte ActionType, bool LongPress)
{
    public override string ToString() => Kind == DeckEventKind.Key
        ? $"tecla: página {Page + 1}, tecla {Index + 1} ({Proto.ActionTypeName(ActionType)}){(LongPress ? ", larga" : "")}"
        : $"encoder: página {Page + 1}, encoder {Index + 1} {Proto.EncoderInputs.ElementAtOrDefault(Input) ?? "?"} ({Proto.ActionTypeName(ActionType)})";
}
