# Optional developer setup. Neither the normal build nor the helper accesses the network.
[CmdletBinding()]
param(
    [string]$Model = 'cohere-transcribe-2.0-nano',
    [ValidateSet('Both','Classic','LLM','PackOnly')][string]$Edition = 'Both',
    [ValidateRange(1,64)][int]$Parallel = 8,
    [string]$VulkanSdk,
    [switch]$Offline,
    [switch]$Alongside,
    [switch]$Package,
    [switch]$List
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$catalog = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'voice\models.json') -Raw | ConvertFrom-Json
if ($List) { $catalog | Select-Object model,source,license,bytes; return }
$entry = $catalog | Where-Object model -eq $Model
if (!$entry) { throw 'Unknown model. Use -List to see the supported speech packs.' }
$cache = Join-Path $root '.cache'
New-Item -ItemType Directory -Path $cache -Force | Out-Null

function Get-VoiceFile([string]$Name,[string]$Hash,[string]$Uri) {
    $path = Join-Path $cache $Name
    if ((Test-Path -LiteralPath $path -PathType Leaf) -and
        (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -eq $Hash) { return $path }
    if ($Offline) { throw "Missing or invalid cached artifact $Name" }
    $partial = "$path.part"
    curl.exe --disable --proto '=https' --fail --location --retry 3 --output $partial $Uri
    if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $partial -Algorithm SHA256).Hash -ne $Hash) {
        throw "Could not verify $Name"
    }
    Move-Item -LiteralPath $partial -Destination $path -Force
    return $path
}

$revision = 'fcdf11ce393741db1bf7a84c9d3b6d74c6684866'
$runtime = Get-VoiceFile 'transcribe.tar.gz' '2549F11A50447B95DB742844B0C1F7C9EB4A9FA9408AA23FF800E34AA7A1A8A2' "https://codeload.github.com/handy-computer/transcribe.cpp/tar.gz/$revision"
$vad = Get-VoiceFile 'vad.gguf' '0d871a800c420fdd5d1b17a3aea4296d1c39608f0ff4a9295eb76457eb1c88e6' 'https://huggingface.co/handy-computer/silero-vad-v6.2-gguf/resolve/a9b2d61c20ae4ddf3644edb34969e8185a485448/silero-vad-v6.2-F32.gguf'
$url = "https://huggingface.co/$($entry.repo)/resolve/$($entry.revision)/$($entry.file)"
$weights = Get-VoiceFile $entry.file $entry.sha256 $url
$license = switch ($entry.license) {
    'apache-2.0' { Join-Path $root 'data\QWEN-LICENSE.txt' }
    'mit' { Get-VoiceFile 'whisper-license.txt' 'B5D65A59060E68C4FF940E1EDDFA6F94B2D68FDF58ED7F4DD57721C997E35E9D' 'https://raw.githubusercontent.com/openai/whisper/main/LICENSE' }
    'other' { Get-VoiceFile 'sensevoice-license.md' '43E61671AAC902B3B60CA4F86F66C0E2B682F1326140FF3A7A7F602B184D8F91' 'https://raw.githubusercontent.com/QwenAudio/SenseVoice/995f3f014d60436dd3f0272b1cad4daa6a46d35c/MODEL_LICENSE.md' }
    'cc-by-4.0' { $null } # Attribution and license link in NOTICE.txt.
    default { throw 'Unknown model license.' }
}
$source = Join-Path $cache "transcribe.cpp-$revision"
tar.exe -xzf $runtime -C $cache
if ($LASTEXITCODE) { throw 'Could not unpack transcribe.cpp.' }
# Cohere V2 leaves the runtime token table empty. Its single-stream greedy
# decoder already computes both logits and argmax. Observe those output rows
# in the freshly extracted, hash-pinned source, without changing generation.
$decoder = Join-Path $source 'src\arch\cohere_v2\model.cpp'
$code = [IO.File]::ReadAllText($decoder)
$anchor = 'ggml_backend_tensor_get(dg.argmax, am.data(), 0, am.size() * sizeof(int32_t));'
$hook = (Join-Path $PSScriptRoot 'voice\cohere_scores.h').Replace('\','/')
if ([Regex]::Matches($code,[Regex]::Escape($anchor)).Count -ne 2 -or !$code.Contains('namespace transcribe::cohere_v2 {')) {
    throw 'The decoder adapter is incompatible with this runtime source.'
}
$code = $code.Replace('namespace transcribe::cohere_v2 {',('#include "' + $hook + '"' + [Environment]::NewLine + 'namespace transcribe::cohere_v2 {'))
$code = $code.Replace($anchor,($anchor + [Environment]::NewLine + '        if (single) shiftlessObserve(m, dg.logits, am);'))
[IO.File]::WriteAllText($decoder,$code)
$backend = 'cpu'
$flags = @('-DTRANSCRIBE_VULKAN=OFF')
if ($VulkanSdk) {
    $sdk = (Resolve-Path -LiteralPath $VulkanSdk).Path.Replace('\','/')
    $backend = 'vulkan'
    $flags = @('-DTRANSCRIBE_VULKAN=ON',"-DVulkan_INCLUDE_DIR=$sdk/include",
        "-DVulkan_LIBRARY=$sdk/lib/libvulkan-1.dll.a","-DVulkan_GLSLC_EXECUTABLE=$sdk/bin/glslc.exe",
        "-DSPIRV-Headers_DIR=$sdk/share/cmake/SPIRV-Headers","-DGGML_VULKAN_SPIRV_INCLUDE_DIR=$sdk/include")
}
$build = Join-Path $cache "voice-$backend"
cmake -S (Join-Path $PSScriptRoot 'voice') -B $build -G 'MinGW Makefiles' -DCMAKE_BUILD_TYPE=Release "-DTRANSCRIBE_SOURCE=$source" @flags
if ($LASTEXITCODE) { throw 'Voice configuration failed.' }
cmake --build $build --target ShiftlessSpeech --parallel $Parallel
if ($LASTEXITCODE) { throw 'Voice compilation failed.' }

$notice = @"
Shiftless Voice for Windows x64 ($backend)
ASR: $($entry.source) under $($entry.license)
Original weights: https://huggingface.co/$($entry.source)
GGUF conversion and Q8_0 quantization by handy-computer: $url
Detector: Silero Team, Silero VAD v6.2, MIT. https://github.com/snakers4/silero-vad
Detector GGUF conversion: https://huggingface.co/handy-computer/silero-vad-v6.2-gguf
Runtime: https://github.com/handy-computer/transcribe.cpp/tree/$revision
Modified by Shiftless to collect competing token scores from the Cohere V2 decoder.
Keep the license files and notices with this pack.
"@
if ($entry.license -eq 'other') { $notice += "`nSenseVoiceSmall by FunAudioLLM / FunASR, Alibaba Group. See model-license.txt." }
if ($entry.license -eq 'cc-by-4.0') { $notice += "`nNVIDIA Parakeet TDT 0.6B v2. https://creativecommons.org/licenses/by/4.0/" }

# Use the same allowlist for installation and redistribution. A cached folder
# can contain stale files from a different model or an interrupted copy.
$noticePath = Join-Path $build 'NOTICE.txt'
[IO.File]::WriteAllText($noticePath,$notice)
$files = [ordered]@{
    'ShiftlessSpeech.exe' = Join-Path $build 'ShiftlessSpeech.exe'
    'vad.gguf' = $vad
    'runtime-license.txt' = Join-Path $source 'LICENSE'
    'THIRD-PARTY-LICENSES.md' = Join-Path $source 'THIRD-PARTY-LICENSES.md'
    'model.gguf' = $weights
    'model-license.txt' = if ($license) { $license } else { $noticePath }
    'NOTICE.txt' = $noticePath
}

function Install-VoicePack([string]$Base) {
    $dir = Join-Path $Base 'voice'
    New-Item -ItemType Directory -Path $dir -Force | Out-Null
    if ((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Use a local voice directory.' }
    if ($Alongside) {
        $dir = Join-Path $dir $entry.model
        New-Item -ItemType Directory -Path $dir -Force | Out-Null
        if ((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Use a local voice directory.' }
    }
    $dest = Join-Path $dir 'model.gguf'
    $current = $null
    if (Test-Path -LiteralPath $dest) {
        $current = (Get-FileHash -LiteralPath $dest).Hash
        if ($current -notin $catalog.sha256) { throw "Refusing to overwrite an unknown speech model at $dest." }
    }
    foreach ($file in $files.GetEnumerator()) {
        $target = Join-Path $dir $file.Key
        if ($file.Key -eq 'model.gguf' -and $current -eq $entry.sha256) { continue }
        # Copy to a sibling first. A failed or interrupted copy cannot truncate
        # the active model or write through a hard link to the download cache.
        $stage = Join-Path $dir ([IO.Path]::GetRandomFileName())
        Copy-Item -LiteralPath $file.Value -Destination $stage
        Move-Item -LiteralPath $stage -Destination $target -Force
    }
    Write-Host "Installed $($entry.model) in $dir"
}

if ($Edition -in 'Both','Classic') { Install-VoicePack (Join-Path $root 'build-classic') }
if ($Edition -in 'Both','LLM') { Install-VoicePack (Join-Path $root 'build') }
if ($Edition -eq 'PackOnly' -or $Package) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $out = Join-Path $root 'out'
    New-Item -ItemType Directory -Path $out -Force | Out-Null
    $temp = Join-Path $out ([IO.Path]::GetRandomFileName())
    $zip = [IO.Compression.ZipFile]::Open($temp,[IO.Compression.ZipArchiveMode]::Create)
    $prefix = if ($Alongside) { "voice/$($entry.model)/" } else { 'voice/' }
    try {
        foreach ($file in $files.GetEnumerator()) {
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $file.Value,
                ($prefix + $file.Key), [IO.Compression.CompressionLevel]::NoCompression) | Out-Null
        }
    } finally { $zip.Dispose() }
    $layout = if ($Alongside) { '-alongside' } else { '' }
    $archive = Join-Path $out "ShiftlessVoice-$($entry.model)-$backend$layout-x64.zip"
    Move-Item -LiteralPath $temp -Destination $archive -Force
    Get-FileHash -LiteralPath $archive
}
