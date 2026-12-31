# Portable editions contain only named files from the matching build.
[CmdletBinding()]
param(
    [ValidateSet('Both','Classic','LLM')][string]$Edition = 'Both',
    [switch]$SplitModel
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'out'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$readme = Get-Content -LiteralPath (Join-Path $root 'README.md') -Raw -Encoding utf8
$manual = Join-Path $root 'docs\playground.md'
$assistance = Join-Path $root 'docs\assistance.md'
$notices = 'NOTICES.txt','MCBOPOMOFO-NOTICE.txt','OPENCC-NOTICE.txt' | ForEach-Object { Join-Path $root "data\$_" }
$common = @($manual, (Join-Path $root 'docs\windows.md'), (Join-Path $root 'docs\apps.example.ini')) + $notices
$model = Join-Path $root 'build\model'
$modelFiles = 'ShiftlessInference.exe','qwen.gguf','llama-license.txt','QWEN-LICENSE.txt' | ForEach-Object { Join-Path $model $_ }
if (Test-Path -LiteralPath (Join-Path $model 'ShiftlessTyping.exe') -PathType Leaf) {
    $modelFiles += 'ShiftlessTyping.exe','typing.bin','mandarin.bin','TYPING-NOTICE.txt' | ForEach-Object { Join-Path $model $_ }
}

function Write-ShiftlessZip {
    param([string]$Name, [string]$Prefix, [string[]]$Files, [switch]$IncludeModel)
    # Stream each file once. The quantized weights need no further compression.
    $dest = Join-Path $out "$Name-x64.zip"
    $temp = Join-Path $out ([IO.Path]::GetRandomFileName())
    $archive = [IO.Compression.ZipFile]::Open($temp, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($file in $Files) {
            $entry = $Prefix + [IO.Path]::GetFileName($file)
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file, $entry,
                [IO.Compression.CompressionLevel]::Optimal) | Out-Null
        }
        if ($IncludeModel) {
            foreach ($file in $modelFiles) {
                $entry = $Prefix + 'model/' + [IO.Path]::GetFileName($file)
                [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file, $entry,
                    [IO.Compression.CompressionLevel]::NoCompression) | Out-Null
            }
        }
    } finally { $archive.Dispose() }
    Move-Item -LiteralPath $temp -Destination $dest -Force
    Get-Item -LiteralPath $dest
}

function Publish-ShiftlessEdition {
    param([string]$Name, [string]$Folder)
    $build = Join-Path $root $Folder
    $probe = Join-Path $build 'ShiftlessProbe.exe'
    $actual = & $probe --edition
    if ($LASTEXITCODE -or $actual -ne $Name) { throw "Expected Shiftless $Name in $build. Run tools\build-editions.ps1." }
    $llm = $Name -eq 'LLM'
    $start = $readme.IndexOf('## Typing guide')
    $end = if ($llm) { $readme.IndexOf('## Scope') } else { $readme.IndexOf('### Local writing tools') }
    if ($start -lt 0 -or $end -le $start) { throw 'Missing typing guide in README.md' }
    $body = $readme.Substring($start, $end - $start).Replace([char]96, [char]39).Replace('**', '')
    $note = if ($llm) { 'Press Ctrl+Shift+F10 to enable optional local writing tools. See assistance.md.' }
            else { 'Classic uses local dictionaries, rules and a compact ranker. It has no generative model.' }
    $intro = @"
Shiftless $Name for Windows x64

Open ShiftlessPad.exe to type in a portable editor. Copy out your work before closing.
If included, open ShiftlessPlayground.exe for examples and benchmarks. See playground.md.
$note

This unsigned preview works offline. Keep editions in separate folders.
Packages with the unregistered keyboard DLL include testing instructions in windows.md.
Dictionary credits are in NOTICES.txt, MCBOPOMOFO-NOTICE.txt and OPENCC-NOTICE.txt.

"@
    $guide = Join-Path $build 'Start here.txt'
    [IO.File]::WriteAllText($guide, ($intro + [Environment]::NewLine + $body), [Text.UTF8Encoding]::new($true))
    $pad = Join-Path $build 'ShiftlessPad.exe'
    $play = Join-Path $build 'ShiftlessPlayground.exe'
    $worker = Join-Path $build 'ShiftlessWorker.exe'
    $files = @($pad, $play, $worker, $probe, $guide, (Join-Path $build 'Shiftless.dll'),
               (Join-Path $build 'ShiftlessTsfTests.exe')) + $common
    $bundle = $llm -and (Test-Path -LiteralPath $modelFiles[0] -PathType Leaf)
    $archiveName = "Shiftless-$Name"
    if ($llm) {
        $files += $assistance
        if (!$bundle -or $SplitModel) { $archiveName += '-slim' }
    }
    Write-ShiftlessZip $archiveName "Shiftless-$Name/" $files -IncludeModel:($bundle -and !$SplitModel)
    if ($llm) {
        # Retain the original download options for standalone apps and the TSF kit.
        Write-ShiftlessZip 'ShiftlessPreview' '' (@($pad, $worker, $guide, $assistance) + $notices)
        Write-ShiftlessZip 'ShiftlessPlayground' '' (@($play, $manual, $assistance) + $notices)
        Write-ShiftlessZip 'ShiftlessIME-dev' '' $files
        if ($bundle -and $SplitModel) { Write-ShiftlessZip 'ShiftlessModel' '' @() -IncludeModel }
    }
}

if ($Edition -ne 'LLM') { Publish-ShiftlessEdition 'Classic' 'build-classic' }
if ($Edition -ne 'Classic') { Publish-ShiftlessEdition 'LLM' 'build' }
$intro = @'
Shiftless for Windows x64

Extract each edition into its own directory, then open ShiftlessPad.exe.
Shiftless-Classic-x64.zip contains the non-LLM build.
Shiftless-LLM-x64.zip includes the local model. Enable assistance with Ctrl+Shift+F10.
Both include ShiftlessPlayground.exe and an unregistered Windows keyboard test kit.

The optional smaller downloads (LLM-slim, Preview, Playground and IME-dev)
use the LLM build. For generation, extract ShiftlessModel-x64.zip beside the app.
ShiftlessSource.zip contains the source and build instructions for both editions.
'@
[IO.File]::WriteAllText((Join-Path $out 'Start here.txt'), $intro)
$items = 'CMakeLists.txt','README.md','spec.md','DESIGN.md','.gitattributes','.gitignore','data','src','win','playground','tools','tests','docs'
$paths = $items | ForEach-Object { Join-Path $root $_ }
$source = Join-Path $out 'ShiftlessSource.zip'
Compress-Archive -LiteralPath $paths -DestinationPath $source -CompressionLevel Optimal -Force
Get-Item -LiteralPath $source
