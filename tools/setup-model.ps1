# Optional local generation for the Windows x64 build. Run once from a
# developer shell with CMake, Git, Node.js and the MSYS2 UCRT64 compiler on PATH.
[CmdletBinding()]
param([ValidateRange(1, 64)][int]$Parallel = 8)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$cache = Join-Path $root '.cache'
$runtime = Join-Path $root 'build-local'
$model = Join-Path $root 'build\model'
New-Item -ItemType Directory -Path $cache, $model -Force | Out-Null

function Get-ShiftlessArtifact {
    param([string]$Uri, [string]$Path, [string]$Sha256)
    if ((Test-Path -LiteralPath $Path -PathType Leaf) -and
        (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -eq $Sha256) { return }

    # A failed or partial download never becomes an input to the build.
    $partial = "$Path.part"
    curl.exe --disable --fail --location --proto '=https' --retry 3 --output $partial $Uri
    if ($LASTEXITCODE -ne 0) { throw "Download failed for $Uri" }
    if ((Get-FileHash -LiteralPath $partial -Algorithm SHA256).Hash -ne $Sha256) {
        throw "SHA-256 mismatch for $partial"
    }
    Move-Item -LiteralPath $partial -Destination $Path -Force
}

$archive = Join-Path $cache 'llama-b6800.tar.gz'
$weights = Join-Path $cache 'qwen.gguf'
$weightsHash = '6A1A2EB6D15622BF3C96857206351BA97E1AF16C30D7A74EE38970E434E9407E'
Get-ShiftlessArtifact -Path $archive `
    -Uri 'https://codeload.github.com/ggml-org/llama.cpp/tar.gz/refs/tags/b6800' `
    -Sha256 'EAF2A570D19AA19334856589153AC6FE0405A673451C8E1DC88B0F5ADD5FFC4C'
Get-ShiftlessArtifact -Path $weights -Sha256 $weightsHash `
    -Uri 'https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF/resolve/91cad51170dc346986eccefdc2dd33a9da36ead9/qwen2.5-1.5b-instruct-q4_k_m.gguf'

$englishJapanese = 'https://huggingface.co/llm-jp/llm-jp-3-150m/resolve/b112feef602fff752e4dac4c30af6a2c2fa41c7a'
$mandarin = 'https://huggingface.co/jingyaogong/MiniMind2-Small/resolve/8c0c0de640cd532fee03d329b95a58c56591b5bc'
Get-ShiftlessArtifact -Path (Join-Path $cache 'llm-jp.safetensors') -Uri "$englishJapanese/model.safetensors" `
    -Sha256 '257D0C9E56FE2B585CC13A0C9550234B30C00ECA021CE23BDA37989DB95B7FB2'
Get-ShiftlessArtifact -Path (Join-Path $cache 'llm-jp-tokenizer.json') -Uri "$englishJapanese/tokenizer.json" `
    -Sha256 '955DC1FA623FAB38CC92A3F4EE172423AE6D73201C4207569BFDF5626BC733F0'
Get-ShiftlessArtifact -Path (Join-Path $cache 'minimind.safetensors') -Uri "$mandarin/model.safetensors" `
    -Sha256 '83BFE6F127C98120A3410AAB65EEE3B66B8301AC352C20B7EFD5E2EB688F6D85'
Get-ShiftlessArtifact -Path (Join-Path $cache 'minimind-tokenizer.json') -Uri "$mandarin/tokenizer.json" `
    -Sha256 'D98595C6AEF70D95F72748582FB9B4F53D76DD58C1AE1DD702AD7C84E1CAF5E4'

Push-Location -LiteralPath $cache
try {
    cmake -E tar xzf $archive
    if ($LASTEXITCODE -ne 0) { throw 'Cannot extract llama.cpp' }
} finally { Pop-Location }

cmake -S (Join-Path $PSScriptRoot 'inference') -B $runtime -G 'MinGW Makefiles' -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw 'Cannot configure ShiftlessInference' }
cmake --build $runtime --target ShiftlessInferenceCheck --parallel $Parallel
if ($LASTEXITCODE -ne 0) { throw 'Cannot build ShiftlessInference' }
ctest --test-dir $runtime --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Local generation verification failed' }

$target = Join-Path $model 'qwen.gguf'
if (Test-Path -LiteralPath $target) {
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $weightsHash) {
        throw "A different model already exists at $target. Move it aside before running setup."
    }
} else {
    try { New-Item -ItemType HardLink -Path $target -Target $weights | Out-Null }
    catch { Copy-Item -LiteralPath $weights -Destination $target }
}
Copy-Item -LiteralPath (Join-Path $cache 'llama.cpp-b6800\LICENSE') -Destination (Join-Path $model 'llama-license.txt')
Copy-Item -LiteralPath (Join-Path $root 'data\QWEN-LICENSE.txt') -Destination $model
Copy-Item -LiteralPath (Join-Path $runtime 'ShiftlessInference.exe') -Destination $model
Copy-Item -LiteralPath (Join-Path $root 'data\TYPING-NOTICE.txt') -Destination $model
foreach ($file in 'typing.bin','mandarin.bin','ShiftlessTyping.exe') {
    Copy-Item -LiteralPath (Join-Path $runtime $file) -Destination $model
}
Write-Output "Installed local generation in $model. Assistance stays off until you enable it."
