param([string]$Porta,[string]$Arquivo)
$ErrorActionPreference='Stop'

function Test-FirmwareLine {
 param([string]$Line)
 return $Line -match '^C4-FINAL6\.2\.2 UM-MCP '
}

function Format-LuzLine {
 param([string]$Line)
 $position=$Line.IndexOf('PWM duty=')
 if($position -lt 0){return $Line}
 $fields=@{}
 foreach($match in [regex]::Matches($Line,'(?:^|\s)(\w+)=([^\s]+)')){
  $fields[$match.Groups[1].Value]=$match.Groups[2].Value
 }
 foreach($required in @('normalNivel','duty','alvo','cortesia','habilitado')){
  if(-not $fields.ContainsKey($required)){return $Line}
 }
 $labels=@{'0'='MIN';'1'='2';'2'='3';'3'='4';'4'='5';'5'='6';'6'='MAX'}
 $raw=$fields['normalNivel']
 $display=if($labels.ContainsKey($raw)){$labels[$raw]}else{'nao mapeado'}
 $duty=0
 if(-not [int]::TryParse($fields['duty'],[ref]$duty) -or $duty -lt 0 -or $duty -gt 255){return $Line}
 $courtesy=if($fields['cortesia'] -eq '1'){'SIM'}else{'NAO'}
 $enabled=if($fields['habilitado'] -eq '1'){'habilitada'}else{'desabilitada'}
 $text=('AIO={0} | codigoCAN={1} | PWM={2}/255 ({3:N1}%) | alvo={4}/255 | cortesia={5} | saida={6}' -f
   $display,$raw,$duty,(100.0*$duty/255),$fields['alvo'],$courtesy,$enabled)
 if($fields.ContainsKey('perdas')){$text+=' | perdas='+$fields['perdas']}
 if($fields.ContainsKey('logs_descartados')){$text+=' | logs_descartados='+$fields['logs_descartados']}
 return $Line.Substring(0,$position)+$text
}

if($Arquivo){
 foreach($line in Get-Content -LiteralPath $Arquivo){Format-LuzLine $line}
 return
}

if(-not $Porta){$Porta=Read-Host 'Porta do Arduino (exemplo COM11)'}
if($Porta -notmatch '^COM\d+$'){throw 'Informe uma porta COM valida.'}
$logRoot=Join-Path $PSScriptRoot 'logs'
New-Item -ItemType Directory -Force -Path $logRoot | Out-Null
$log=Join-Path $logRoot ((Get-Date -Format 'yyyyMMdd-HHmmss-fff')+'-luz-pwm.log')
$writer=[IO.StreamWriter]::new($log,$false,[Text.UTF8Encoding]::new($false))
$writer.AutoFlush=$true
$port=[IO.Ports.SerialPort]::new($Porta,115200,[IO.Ports.Parity]::None,8,[IO.Ports.StopBits]::One)
$port.DtrEnable=$false;$port.NewLine="`n";$port.ReadTimeout=300;$port.WriteTimeout=1000
try{
 Write-Host 'MONITOR C4-FINAL6.2.2 - brilho baixo e rastreio15B.'
 Write-Host 'AIO mostra o rotulo da tela; codigoCAN mostra o valor interno.'
 Write-Host 'Ambiente: ignicao + lanternas. MIN apaga. Cortesia tem prioridade.'
 Write-Host 'Feche o AIO Assist antes de abrir este monitor. Ctrl+C para sair.'
 $port.Open();Start-Sleep -Milliseconds 2300;$port.DiscardInBuffer()
 $port.WriteLine('!INFO')
 $identified=$false;$deadline=[DateTime]::UtcNow.AddSeconds(3)
 while([DateTime]::UtcNow -lt $deadline){
  try{
   $line=$port.ReadLine().TrimEnd("`r")
   if($line){
    $entry=(Get-Date -Format 'HH:mm:ss.fff')+' '+$line
    Write-Host $entry;$writer.WriteLine($entry)
    if(Test-FirmwareLine $line){$identified=$true;break}
   }
  }catch [TimeoutException]{}
 }
 if(-not $identified){throw 'Firmware6.2.2 nao identificado; confira a gravacao e a COM. Log parcial preservado.'}
 $port.WriteLine('!STATUS');$port.WriteLine('!MONON')
 $nextStatus=[DateTime]::UtcNow.AddSeconds(5)
 Write-Host ('Log bruto preservado: '+$log)
 Write-Host 'Escala: MIN=0; 2=1; 3=2; 4=4; 5=12; 6=24; MAX=48 (PWM de255).'
 Write-Host 'Teste com cortesia apagada e lanternas ligadas. Espere 3s no ultimo nivel.'
 while($true){
  if([DateTime]::UtcNow -ge $nextStatus){$port.WriteLine('!STATUS');$nextStatus=[DateTime]::UtcNow.AddSeconds(5)}
  try{
   $line=$port.ReadLine().TrimEnd("`r")
   if($line){
    $timestamp=Get-Date -Format 'HH:mm:ss.fff'
    $writer.WriteLine($timestamp+' '+$line)
    Write-Host ($timestamp+' '+(Format-LuzLine $line))
   }
  }catch [TimeoutException]{}
 }
}finally{
 if($port.IsOpen){try{$port.WriteLine('!MONOFF')}catch{};$port.Close()}
 $port.Dispose();$writer.Dispose()
}
