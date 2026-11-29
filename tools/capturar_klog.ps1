# Passive capture only: does not send a payload, reboot, or change console files.
# Enable GoldHEN Klog Server, then: .\capturar_klog.ps1 -IP 192.168.1.123
param([Parameter(Mandatory=$true)][string]$IP,[string]$Destino=(Join-Path $PWD ("ps4-klog-"+(Get-Date -Format "yyyyMMdd-HHmmss")+".log")),[ValidateRange(10,600)][int]$Segundos=180)
$ErrorActionPreference="Stop"
$addr=[System.Net.IPAddress]::Parse($IP)
$c=New-Object System.Net.Sockets.TcpClient
$f=$null
try {
    $task=$c.ConnectAsync($addr,3232)
    if(-not $task.Wait(5000)){throw "Klog nao respondeu em 5 segundos."}
    $s=$c.GetStream()
    $f=[System.IO.File]::Open($Destino,[System.IO.FileMode]::CreateNew,[System.IO.FileAccess]::Write,[System.IO.FileShare]::Read)
    $b=New-Object byte[] 8192
    $until=(Get-Date).AddSeconds($Segundos)
    Write-Host "Captura passiva em $Destino. Nenhum payload sera enviado."
    while((Get-Date) -lt $until){
        if($s.DataAvailable){$n=$s.Read($b,0,$b.Length);if($n -eq 0){break};$f.Write($b,0,$n);$f.Flush()}
        elseif($c.Client.Poll(1000,[System.Net.Sockets.SelectMode]::SelectRead) -and $c.Available -eq 0){break}
        else {Start-Sleep -Milliseconds 100}
    }
} finally {
    if($f){$f.Dispose()}
    $c.Dispose()
}
Write-Host "Captura encerrada. O arquivo pode estar vazio se o servidor nao enviou dados."
