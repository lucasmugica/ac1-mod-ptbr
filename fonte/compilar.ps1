# Compila a binkw32.dll (32 bits, sem CRT). So precisa do LLVM para Windows (clang + lld): https://github.com/llvm/llvm-project/releases
#   .\compilar.ps1 -Llvm "C:\Program Files\LLVM\bin"
param([string]$Llvm='C:\Program Files\LLVM\bin',[string]$Saida="$PSScriptRoot\..\pacote\binkw32.dll",[string[]]$Extra=@(),[string]$Mapa="$env:TEMP\ac1-binkw32.map")
$ErrorActionPreference='Stop'; $d=$PSScriptRoot; $t=Join-Path $env:TEMP 'ac1-lld'; New-Item -ItemType Directory -Force $t | Out-Null
if(-not (Test-Path "$Llvm\lld-link.exe")){ Copy-Item "$Llvm\lld.exe" "$t\lld-link.exe" -Force }
$env:Path="$t;$Llvm;$env:Path"
& "$Llvm\clang.exe" --target=i686-pc-windows-msvc -O1 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mno-sse -mno-mmx -Wall -Wextra -Wno-unused-parameter @Extra -nostdlib -fuse-ld=lld -shared "$d\conquistas.c" -o $Saida "-Wl,/def:$d\binkw32.def,/entry:DllMain,/nodefaultlib,/subsystem:windows,/dynamicbase:no,/map:$Mapa"
if($LASTEXITCODE){ throw "clang falhou ($LASTEXITCODE)" }
$b=[IO.Path]::ChangeExtension($Saida,$null); Remove-Item "${b}lib","${b}exp" -ErrorAction SilentlyContinue
"$((Get-Item $Saida).Length) bytes, sha256 $((Get-FileHash $Saida).Hash)"
