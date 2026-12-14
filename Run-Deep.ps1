param(
    [ValidateSet("riscv","loongarch")][string]$Arch = "riscv",
    [ValidateSet("demo","shell","build","test","crash","three")][string]$Action = "demo"
)
$ErrorActionPreference = "Stop"
$local = Join-Path (Split-Path $PSScriptRoot -Parent) ".build"
$oldPath = $env:Path
$oldCache = $env:ZIG_GLOBAL_CACHE_DIR
$oldLocal = $env:ZIG_LOCAL_CACHE_DIR
$oldUTF8 = $env:PYTHONUTF8
Push-Location -LiteralPath $PSScriptRoot
try {
    if (Test-Path -LiteralPath "$local/pylib/ziglang/zig.exe") {
        $env:Path = "$local/ucrt64/bin;$local/pylib/ziglang;$env:Path"
        $env:ZIG_GLOBAL_CACHE_DIR = "$local/zig-cache"
        $env:ZIG_LOCAL_CACHE_DIR = "$local/local"
    }
    $env:PYTHONUTF8 = "1"
    if (-not (Get-Command perl -ErrorAction SilentlyContinue)) {
        $git = (Get-Command git).Source
        $bin = Join-Path (Split-Path (Split-Path $git -Parent) -Parent) "usr/bin"
        $env:Path += ";$bin"
    }
    foreach ($exe in "python","perl","zig","qemu-system-$($Arch)64") {
        if (-not (Get-Command $exe -ErrorAction SilentlyContinue)) {
            throw "Missing $exe. See docs/RUN.md"
        }
    }
    if ($Action -eq "build" -or !(Test-Path "build/$Arch/fs.img") -or !(Test-Path "build/$Arch/kernel/kernel")) {
        python tools/build.py $Arch
        if ($LASTEXITCODE) { throw "Build failed" }
    }
    switch ($Action) {
        "demo" { python tools/guest.py --cpus 3 $Arch "deepcheck" "mkdir /mnt" "mkdir /fat" "mount ext2 /mnt" "mount fat32 /fat" "echo before > /mnt/check" "echo stable > /fat/check" "deepcheck run" "cat /mnt/check" "cat /fat/check" "echo SHELL_ALIVE" }
        "shell" { python tools/guest.py $Arch }
        "test" { python tools/verify.py $Arch }
        "crash" { python tools/crash.py $Arch }
        "three" { python tools/three.py $Arch }
    }
    if ($LASTEXITCODE) { throw "$Action failed" }
} finally {
    $env:Path=$oldPath
    $env:ZIG_GLOBAL_CACHE_DIR=$oldCache
    $env:ZIG_LOCAL_CACHE_DIR=$oldLocal
    $env:PYTHONUTF8=$oldUTF8
    Pop-Location
}
