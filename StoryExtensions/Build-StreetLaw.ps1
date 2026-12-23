#requires -Version 7.3
$ErrorActionPreference='Stop'
if($PSScriptRoot -ine 'E:\GTA\ModsDev\StoryExtensions'){throw 'Workspace changed'}
Set-Location $PSScriptRoot
$B="$PSScriptRoot\build"
$env:TEMP=$env:TMP="$B\tmp"
$env:CARGO_HOME="$B\cargo"
$env:CARGO_TARGET_DIR="$B\target"
$env:ZIG_GLOBAL_CACHE_DIR="$B\zig"
$env:ZIG_LOCAL_CACHE_DIR="$B\local"
$env:Path="$B;E:\GTA\ModsDev\_tools\rust-1.90.0-windows-gnu\bin;$env:Path"
$env:RUSTFLAGS="-Clinker=rust-lld -Clinker-flavor=ld.lld -Clink-self-contained=yes"
$zig='E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe'
& $zig cc -Os src/dlltool.c -o "$B/dlltool.exe"
foreach($name in 'guard','bridge'){
 & $zig cc -std=c11 -O2 -fms-extensions -Isrc/up309/include -c "src/up327/src/$name.c" -o "$B/$name.o"
 if($LASTEXITCODE){throw "C compilation failed $name"}
 $env:RUSTFLAGS+=" -Clink-arg=$B/$name.o"
}
cargo test --locked --manifest-path src/up327/Cargo.toml --lib
if($LASTEXITCODE){throw 'StreetLaw tests failed'}
cargo rustc --manifest-path src/up327/Cargo.toml --lib --release --locked -- -Clink-arg=--entry=DllMainCRTStartup
if($LASTEXITCODE){throw 'StreetLaw build failed'}




