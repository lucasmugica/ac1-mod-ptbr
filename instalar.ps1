# Instalador do ac1-mod-ptbr. Clique duas vezes no INSTALAR.cmd ou rode:
#   .\instalar.ps1                                             pergunta tudo
#   .\instalar.ps1 -Pasta "D:\Steam\steamapps\common\Assassin's Creed"            PC
#   .\instalar.ps1 -Ps5 192.168.0.10 -Porta 2121               PS5 com a Playden, por FTP
#   -Partes traducao,legendas,mapa,minimapa,indetectavel       o que instalar (padrão: traducao,legendas,mapa)
#      minimapa = o mapa mais o minimapa de coleta: só bandeiras e templários, mostrando 5x mais longe (esconde os ícones das missões)
#   -Acao instalar | remover | conferir
# O que ele garante: a binkw32.dll original é copiada para a pasta backup antes de qualquer troca, cada arquivo enviado é lido de volta e
# comparado, e arquivo que ele não reconhece não é apagado. FECHE O JOGO antes de instalar ou remover.
param([string]$Pasta,[string]$Ps5,[int]$Porta=2121,[string]$PastaPs5,[string]$Partes,[ValidateSet('instalar','remover','conferir')][string]$Acao,[switch]$SemPerguntas)
try { [Console]::OutputEncoding=[Text.Encoding]::UTF8 } catch {}
$ErrorActionPreference='Stop'; $aqui=$PSScriptRoot; $pac=Join-Path $aqui 'pacote'
$tmp=Join-Path ([IO.Path]::GetTempPath()) "ac1-mod-$PID"; New-Item -ItemType Directory -Force $tmp | Out-Null

$ARQ=[ordered]@{
  traducao     = @('ac1-ptbr.bin')
  legendas     = @('SubtitleSynchAC1.asi','SubtitleSynchAC1.ini','subtitles.json','subtitles_secondary.json','subtitles.ttf')
  mapa         = @('ac1-mapa.bin')
  indetectavel = @('ac1-invisivel.txt') }
$arqColeta='ac1-mapa-coleta.bin'   # vai para a pasta do jogo com o nome ac1-mapa.bin

# ---------- acesso aos arquivos: pasta do PC ou FTP ----------
function Invoke-Ftp([string[]]$a) { $ErrorActionPreference='Continue'; $r=& curl.exe -sS --connect-timeout 10 --max-time 180 --ftp-method nocwd @a 2>&1; $script:curlCod=$LASTEXITCODE; ($r | ForEach-Object { "$_" }) -join " " }
function Url([string]$c) { "ftp://${Ps5}:${Porta}/" + (($c -split '/' | ForEach-Object { [uri]::EscapeDataString($_) }) -join '/') }
# baixa para um arquivo local e devolve o caminho; $null se não existe
function Ler([string]$nome) {
  $f=Join-Path $tmp ("lido-" + $nome); Remove-Item -LiteralPath $f -ErrorAction SilentlyContinue
  if(-not $Ps5){ $o=Join-Path $script:G $nome; if(-not (Test-Path -LiteralPath $o)){ return $null }; Copy-Item -LiteralPath $o $f; return $f }
  $m=Invoke-Ftp @('-o',$f,(Url "$script:G/$nome"))
  if($curlCod -eq 0){ if(-not (Test-Path -LiteralPath $f)){ [IO.File]::WriteAllBytes($f,(New-Object byte[] 0)) }; return $f }
  if($curlCod -eq 78 -or $curlCod -eq 19){ return $null }           # 78 e 19 = o servidor diz que o arquivo não existe
  throw "não consegui ler $nome por FTP (curl $curlCod): $m" }
function Hash([string]$f) { if($f){ (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash } }
function Comando([string[]]$q) { $a=@(); foreach($x in $q){ $a+='-Q'; $a+=$x }; $m=Invoke-Ftp ($a+@('--head',"ftp://${Ps5}:${Porta}/")); if($curlCod){ throw "o FTP recusou: $($q -join ' ; ') ($m)" } }
function Enviar([string]$local,[string]$nome) {
  if($Ps5){ $m=Invoke-Ftp @('-T',$local,(Url "$script:G/$nome")); if($curlCod){ throw "falha ao enviar $nome (curl $curlCod): $m" }; Comando @("*SITE CHMOD 0666 $script:G/$nome") }
  else { Copy-Item -LiteralPath $local (Join-Path $script:G $nome) -Force }
  if((Hash (Ler $nome)) -ne (Hash $local)){ throw "$nome chegou diferente do enviado" } }
function Renomear([string]$de,[string]$para) { if($Ps5){ Comando @("RNFR $script:G/$de","RNTO $script:G/$para") } else { Move-Item -LiteralPath (Join-Path $script:G $de) (Join-Path $script:G $para) } }
function Apagar([string]$nome) { if($Ps5){ Comando @("DELE $script:G/$nome") } else { Remove-Item -LiteralPath (Join-Path $script:G $nome) } }

# ---------- reconhecer a binkw32.dll ----------
$script:FUN=@(Get-Content (Join-Path $aqui 'fonte\binkw32.def') | ForEach-Object { if($_ -match '^\s*"?(_[^\s"=]+)"?\s*='){ $Matches[1] } })
function Tipo([string]$f) {
  if(-not $f){ return 'nenhuma' }
  $t=[Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($f))
  if($t.Contains('ac1-conquistas.log')){ return 'mod' }
  foreach($n in $script:FUN){ if(-not $t.Contains($n)){ return 'desconhecida' } }; 'original' }

# ---------- cópia de segurança e troca ----------
$bk=Join-Path $aqui ("backup\" + (Get-Date -Format 'yyyy-MM-dd_HHmmss'))
function Guardar([string]$f,[string]$nome) { New-Item -ItemType Directory -Force $bk | Out-Null; $d=Join-Path $bk $nome; Copy-Item -LiteralPath $f $d; if((Hash $d) -ne (Hash $f)){ throw "a cópia de $nome não confere" }; "  cópia do anterior: $d" }
function Trocar([string]$local,[string]$nome) {
  $at=Ler $nome; if($at -and (Hash $at) -eq (Hash $local)){ "  $nome já está certo"; return }
  if($at){ Guardar $at $nome }
  Enviar $local "$nome.novo"
  if($at){ if(Ler "$nome.antes"){ Apagar "$nome.antes" }; Renomear $nome "$nome.antes" }
  try { Renomear "$nome.novo" $nome } catch { if($at){ Renomear "$nome.antes" $nome }; throw }
  if($at){ Apagar "$nome.antes" }; "  $nome instalado" }

# ---------- perguntas ----------
function Perguntar([string]$t,[string]$padrao) { $r=Read-Host "$t$(if($padrao){" [$padrao]"})"; if($r){ $r.Trim().Trim('"') } else { $padrao } }
$interativo=-not ($Pasta -or $Ps5) -and -not $SemPerguntas
if($interativo){
  ''; 'Assassin''s Creed 1: tradução, legendas, mapa e indetectável'; 'FECHE O JOGO antes de continuar.'; ''
  if((Perguntar 'Onde está o jogo? 1 = neste PC, 2 = PS5 com a Playden' '1') -eq '2'){ $Ps5=Perguntar 'IP do PS5' ''; $Porta=[int](Perguntar 'Porta do FTP' '2121') }
  else { $Pasta=Perguntar 'Pasta do jogo (onde está o AssassinsCreed_Dx10.exe)' "C:\Program Files (x86)\Steam\steamapps\common\Assassin's Creed" }
  if(-not $Acao){ $Acao=@{'1'='instalar';'2'='remover';'3'='conferir'}[(Perguntar 'O que fazer? 1 = instalar, 2 = remover tudo, 3 = só conferir' '1')] }
  if($Acao -eq 'instalar' -and -not $Partes){
    $l=@(); foreach($p in @(@('traducao','Tradução dos menus e tutoriais','s'),@('legendas','Legendas em português','s'),@('mapa','Bandeiras e templários no mapa','s'),@('indetectavel','Indetectável (cheat: guardas não te notam)','n'))){ if((Perguntar "$($p[1])? s/n" $p[2]) -match '^[sSyY]'){ $l+=$p[0]; if($p[0] -eq 'mapa' -and (Perguntar '  Minimapa só com bandeiras e templários, 5x mais longe? Esconde os ícones das missões, bom para depois de zerar. s/n' 'n') -match '^[sSyY]'){ $l+='minimapa' } } }
    $Partes=$l -join ',' } }
if(-not $Acao){ $Acao='instalar' }; if(-not $PSBoundParameters.ContainsKey('Partes') -and -not $interativo){ $Partes='traducao,legendas,mapa' }
$sel=@($Partes -split '[,; ]+' | Where-Object { $_ }); $coleta=$sel -contains 'minimapa'; $sel=@($sel | Where-Object { $_ -ne 'minimapa' }); if($coleta -and $sel -notcontains 'mapa'){ $sel+='mapa' }
foreach($p in $sel){ if(-not $ARQ.Contains($p)){ throw "parte desconhecida: $p (use $($ARQ.Keys -join ', '), minimapa)" } }

try {
  # ---------- achar a pasta ----------
  if($Ps5){
    if(-not (Get-Command curl.exe -ErrorAction SilentlyContinue)){ throw 'falta o curl.exe (já vem no Windows 10 1803 ou mais novo)' }
    $cand=if($PastaPs5){ @($PastaPs5.TrimEnd('/')) } else { '/mnt/ext1/playden/games/15100','/data/playden/games/15100','/mnt/ext0/playden/games/15100' }
    foreach($c in $cand){ $script:G=$c; if(Ler 'binkw32.dll'){ break }; $script:G=$null }
    if(-not $script:G){ throw "não achei o jogo em $($cand -join ' nem em '). Use -PastaPs5 com a pasta certa" } }
  else {
    if(-not $Pasta){ throw 'diga a pasta com -Pasta ou o PS5 com -Ps5' }
    $script:G=(Resolve-Path -LiteralPath $Pasta).Path
    if(-not (Test-Path -LiteralPath (Join-Path $script:G 'AssassinsCreed_Dx10.exe'))){ throw "não achei o AssassinsCreed_Dx10.exe em $script:G" }
    if($Acao -ne 'conferir' -and (Get-Process -Name 'AssassinsCreed*' -ErrorAction SilentlyContinue)){ throw 'o jogo está aberto, feche e rode de novo' } }
  "Pasta do jogo: $script:G"
  $fb=Ler 'binkw32.dll'; $fo=Ler 'binkw32_orig.dll'; $b=Tipo $fb; $o=Tipo $fo
  "binkw32.dll: $b | binkw32_orig.dll: $o"

  if($Acao -eq 'conferir'){
    foreach($p in $ARQ.Keys){ foreach($n in $ARQ[$p]){ $f=Ler $n; "  {0,-13}{1,-28}{2}" -f $p,$n,$(if(-not $f){'não instalado'}elseif((Hash $f) -eq (Hash (Join-Path $pac $n))){'instalado'}elseif($n -eq 'ac1-mapa.bin' -and (Hash $f) -eq (Hash (Join-Path $pac $arqColeta))){'instalado, com o minimapa de coleta'}else{'outra versão'}) } }
    "  {0,-13}{1,-28}{2}" -f 'controle','EaglePatchAC1.asi',$(if(Ler 'EaglePatchAC1.asi'){'instalado'}else{'não instalado'})
  }
  elseif($Acao -eq 'instalar'){
    if($b -eq 'mod'){ if($o -ne 'original'){ throw 'a binkw32.dll do mod está lá, mas a original (binkw32_orig.dll) não. Recupere pela Steam (Verificar integridade) e rode de novo' } }
    elseif($b -eq 'original'){ Guardar $fb 'binkw32.dll'; if((Hash $fo) -ne (Hash $fb)){ if($fo){ Guardar $fo 'binkw32_orig.dll'; Apagar 'binkw32_orig.dll' }; Enviar $fb 'binkw32_orig.dll' } }
    else { throw "a binkw32.dll dessa pasta é $b (outro mod ou outra versão do jogo). Não mexi em nada" }
    foreach($p in $sel){ foreach($n in $ARQ[$p]){ $l=if($coleta -and $n -eq 'ac1-mapa.bin'){ $arqColeta } else { $n }; Trocar (Join-Path $pac $l) $n } }
    foreach($n in 'EaglePatchAC1.asi','EaglePatchAC1.ini'){ $l=Join-Path $aqui "terceiros\$n"; if(Test-Path -LiteralPath $l){ if($n -like '*.ini' -and (Ler $n)){ "  $n mantido como está" } else { Trocar $l $n } } }
    Trocar (Join-Path $pac 'binkw32.dll') 'binkw32.dll'          # por último: só entra quando o resto já está no lugar
    if((Tipo (Ler 'binkw32.dll')) -ne 'mod' -or (Tipo (Ler 'binkw32_orig.dll')) -ne 'original'){ throw 'a conferência final falhou' }
    ''; "PRONTO. Instalado: $($sel -join ', ')$(if($coleta){', minimapa de coleta'})."
    if(-not (Ler 'EaglePatchAC1.asi')){ 'Controle: o EaglePatchAC1 não está na pasta. Sem ele o controle pode não funcionar, veja o README.' }
  }
  else {
    if($b -eq 'mod'){
      if($o -ne 'original'){ throw 'não achei a binkw32_orig.dll original. Não mexi em nada. Recupere pela Steam (Verificar integridade dos arquivos)' }
      Renomear 'binkw32.dll' 'binkw32.dll.mod'
      try { Renomear 'binkw32_orig.dll' 'binkw32.dll' } catch { Renomear 'binkw32.dll.mod' 'binkw32.dll'; throw }
      if((Tipo (Ler 'binkw32.dll')) -ne 'original'){ throw 'a conferência falhou' }; Apagar 'binkw32.dll.mod'; '  binkw32.dll original de volta' }
    elseif($b -ne 'original'){ throw "a binkw32.dll dessa pasta é $b. Não mexi em nada" }
    foreach($p in $ARQ.Keys){ foreach($n in $ARQ[$p]){ $f=Ler $n; if($f){ if((Hash $f) -ne (Hash (Join-Path $pac $n)) -and -not ($n -eq 'ac1-mapa.bin' -and (Hash $f) -eq (Hash (Join-Path $pac $arqColeta)))){ Guardar $f $n }; Apagar $n; "  $n removido" } } }
    ''; 'PRONTO. O jogo voltou ao original. O EaglePatchAC1, se estiver na pasta, foi mantido.'
  }
}
catch { ''; "ERRO: $($_.Exception.Message)"; $falhou=$true }
finally { Remove-Item -Recurse -Force -LiteralPath $tmp -ErrorAction SilentlyContinue; if($interativo){ ''; Read-Host 'Enter para fechar' | Out-Null } }
if($falhou){ exit 1 }
