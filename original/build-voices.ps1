# Genera las voces de los rivales (assets/voices/*.m4a) con Piper, voces neuronales libres que funcionan sin conexión.
# Necesita una carpeta con piper\piper.exe y los modelos de voz que indica rivals.js (*.onnx y *.onnx.json):
#   https://github.com/rhasspy/piper/releases (piper_windows_amd64.zip)
#   https://huggingface.co/rhasspy/piper-voices/tree/main/es/es_ES (davefx y sharvard, calidad medium)
# Uso: powershell -ExecutionPolicy Bypass -File build-voices.ps1 -PiperDir C:\ruta\a\piper-dl
# Con -Events twenty,forty solo rehace esas situaciones, y con -Who tu solo esa voz; el resto queda como estaba.
param([Parameter(Mandatory)][string]$PiperDir, [string[]]$Events, [string[]]$Who)
$Events = @($Events | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Runtime.WindowsRuntime
[void][Windows.Storage.StorageFile,Windows.Storage,ContentType=WindowsRuntime]
[void][Windows.Media.Transcoding.MediaTranscoder,Windows.Media.Transcoding,ContentType=WindowsRuntime]
[void][Windows.Media.MediaProperties.MediaEncodingProfile,Windows.Media.MediaProperties,ContentType=WindowsRuntime]

# Retoque de cada WAV: recorta silencios, iguala el volumen y cambia el tono del personaje
# (declarar otra frecuencia de muestreo sube o baja el tono; Piper ya compensa la velocidad con length).
Add-Type -TypeDefinition @'
using System; using System.IO;
public static class VoiceWav {
  public static void Process(string path, double pitch) {
    byte[] b = File.ReadAllBytes(path);
    int rate = BitConverter.ToInt32(b, 24);
    int pos = 12, data = -1, size = 0;
    while (pos + 8 <= b.Length) {
      string id = System.Text.Encoding.ASCII.GetString(b, pos, 4);
      int len = BitConverter.ToInt32(b, pos + 4);
      if (id == "data") { data = pos + 8; size = Math.Min(len, b.Length - data); break; }
      pos += 8 + len + (len & 1);
    }
    if (data < 0) throw new Exception("WAV sin datos: " + path);
    int n = size / 2;
    short[] s = new short[n];
    Buffer.BlockCopy(b, data, s, 0, n * 2);
    int peak = 1, first = n, last = 0;
    for (int i = 0; i < n; i++) {
      int a = Math.Abs((int)s[i]);
      if (a > peak) peak = a;
      if (a > 500) { if (i < first) first = i; last = i; }
    }
    int pad = rate * 6 / 100;
    first = Math.Max(0, first - pad); last = Math.Min(n - 1, last + pad * 2);
    if (first > last) { first = 0; last = n - 1; }
    double gain = Math.Min(3.0, 29000.0 / peak);
    int count = last - first + 1;
    short[] o = new short[count];
    for (int i = 0; i < count; i++) o[i] = (short)Math.Max(-32768, Math.Min(32767, Math.Round(s[first + i] * gain)));
    int outRate = (int)Math.Round(rate * pitch);
    using (var w = new BinaryWriter(File.Create(path))) {
      w.Write(System.Text.Encoding.ASCII.GetBytes("RIFF")); w.Write(36 + count * 2);
      w.Write(System.Text.Encoding.ASCII.GetBytes("WAVEfmt ")); w.Write(16); w.Write((short)1); w.Write((short)1);
      w.Write(outRate); w.Write(outRate * 2); w.Write((short)2); w.Write((short)16);
      w.Write(System.Text.Encoding.ASCII.GetBytes("data")); w.Write(count * 2);
      byte[] raw = new byte[count * 2]; Buffer.BlockCopy(o, 0, raw, 0, raw.Length); w.Write(raw);
    }
  }
}
'@

$ext = [System.WindowsRuntimeSystemExtensions].GetMethods()
$asTaskOp = $ext | Where-Object { $_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Length -eq 1 -and
    $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' } | Select-Object -First 1
$asTaskProgress = $ext | Where-Object { $_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Length -eq 1 -and
    $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncActionWithProgress`1' } | Select-Object -First 1
# El antivirus a veces bloquea un instante el WAV recién escrito: se reintenta.
function Invoke-Retry([scriptblock]$action) {
    for ($try = 1; ; $try++) {
        try { & $action; return } catch { if ($try -ge 40) { throw } ; Start-Sleep -Milliseconds 250 }
    }
}
function Wait-Op($operation, [type]$type) { $asTaskOp.MakeGenericMethod($type).Invoke($null, @($operation)).GetAwaiter().GetResult() }

$piper = Join-Path $PiperDir 'piper\piper.exe'
if (!(Test-Path $piper)) { throw "No encuentro $piper" }
$source = Get-Content -Raw -Encoding UTF8 (Join-Path $PSScriptRoot 'rivals.js')
# Los tres personajes (RIVALS) y tu voz (SELF).
$parts = [regex]::Match($source, '(?s)^const RIVALS = (\[.*?\n\]);.*?const SELF = (\{.*\});\s*$')
$rivals = @($parts.Groups[1].Value | ConvertFrom-Json | ForEach-Object { $_ }) + @($parts.Groups[2].Value | ConvertFrom-Json)
if ($Who) { $rivals = @($rivals | Where-Object { $Who -contains $_.id }) }
$output = Join-Path $PSScriptRoot 'assets/voices'
[void](New-Item -ItemType Directory -Force -Path $output)
Get-ChildItem $output -Include *.wav, *.m4a -Recurse | Where-Object { $part = $_.BaseName.Split('-'); (!$Events -or $Events -contains $part[1]) -and (!$Who -or $Who -contains $part[0]) } | ForEach-Object { $file = $_; Invoke-Retry { Remove-Item $file.FullName } }
$output = (Resolve-Path $output).Path
$folder = Wait-Op ([Windows.Storage.StorageFolder]::GetFolderFromPathAsync($output)) ([Windows.Storage.StorageFolder])
$profile = [Windows.Media.MediaProperties.MediaEncodingProfile]::CreateM4a([Windows.Media.MediaProperties.AudioEncodingQuality]::Low)
# Voz: mono, 24 kHz, 48 kbps. Suficiente para hablar y ligero para el móvil.
$profile.Audio.ChannelCount = 1
$profile.Audio.SampleRate = 24000
$profile.Audio.Bitrate = 48000
$transcoder = New-Object Windows.Media.Transcoding.MediaTranscoder
$utf8 = New-Object System.Text.UTF8Encoding($false)

foreach ($rival in $rivals) {
    $voice = $rival.piper
    $model = Join-Path $PiperDir "$($voice.model).onnx"
    if (!(Test-Path $model)) { throw "Falta el modelo $model" }
    # Piper lee una frase por línea en JSON y escribe cada una en su archivo: un solo arranque por personaje.
    $jobs = foreach ($event in $rival.lines.PSObject.Properties) {
        if ($Events -and $Events -notcontains $event.Name) { continue }
        for ($i = 0; $i -lt $event.Value.Count; $i++) {
            $text = $event.Value[$i]
            # Las veinte dicen el palo: una voz por cada uno.
            $suits = if ($text.Contains('{palo}')) { 'oros', 'copas', 'espadas', 'bastos' } else { '' }
            foreach ($suit in $suits) {
                $name = (@($rival.id, $event.Name, $suit, $i) | Where-Object { "$_" }) -join '-'
                [pscustomobject]@{ name = $name; wav = Join-Path $output "$name.wav"; text = $text.Replace('{palo}', $suit) }
            }
        }
    }
    # Solo los modelos con varias voces aceptan speaker_id (a los de una sola voz los tumba).
    # (Se lee con una expresión: el mapa de fonemas tiene claves 'x' y 'X', que ConvertFrom-Json no admite.)
    $speakers = [int]([regex]::Match((Get-Content -Raw -Encoding UTF8 "$model.json"), '"num_speakers"\s*:\s*(\d+)').Groups[1].Value)
    $lines = ($jobs | ForEach-Object {
        $line = @{ text = $_.text; output_file = $_.wav }
        if ($speakers -gt 1) { $line.speaker_id = [int]$voice.speaker }
        $line | ConvertTo-Json -Compress
    }) -join "`n"
    $list = Join-Path $env:TEMP "piper-$($rival.id).jsonl"
    [System.IO.File]::WriteAllText($list, $lines + "`n", $utf8)
    Write-Host "$($rival.name): $($jobs.Count) frases"
    # La lista entra tal cual (UTF-8) por la entrada estándar: una tubería de PowerShell 5 rompería las tildes.
    $piperArgs = "-m `"$model`" --json-input --length_scale $($voice.length) --noise_scale $($voice.noise) --noise_w $($voice.noiseW) -q"
    $run = Start-Process -FilePath $piper -ArgumentList $piperArgs -RedirectStandardInput $list -RedirectStandardOutput "$list.out" -NoNewWindow -Wait -PassThru
    if ($run.ExitCode) { throw "Piper falló con $($rival.name)" }
    Remove-Item $list, "$list.out"

    foreach ($job in $jobs) {
        if (!(Test-Path $job.wav)) { throw "Piper no generó $($job.name)" }
        Invoke-Retry { [VoiceWav]::Process($job.wav, [double]$voice.pitch) }
        $wav = Wait-Op ([Windows.Storage.StorageFile]::GetFileFromPathAsync($job.wav)) ([Windows.Storage.StorageFile])
        $m4a = Wait-Op ($folder.CreateFileAsync("$($job.name).m4a", [Windows.Storage.CreationCollisionOption]::ReplaceExisting)) ([Windows.Storage.StorageFile])
        $prepared = Wait-Op ($transcoder.PrepareFileTranscodeAsync($wav, $m4a, $profile)) ([Windows.Media.Transcoding.PrepareTranscodeResult])
        if (!$prepared.CanTranscode) { throw "No se pudo convertir $($job.name) ($($prepared.FailureReason))" }
        [void]$asTaskProgress.MakeGenericMethod([double]).Invoke($null, @($prepared.TranscodeAsync())).GetAwaiter().GetResult()
        Invoke-Retry { Remove-Item $job.wav }
    }
}
Write-Host "Listo: $((Get-ChildItem $output -Filter *.m4a).Count) voces en $output"
