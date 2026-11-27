# Download original verified PS4 Multiboot assets into an FTP-ready layout.
# Run in PowerShell: powershell -NoProfile -File .\baixar_multiboot.ps1
param([string]$Destino = (Join-Path $PSScriptRoot "Multiboot_FTP"))
$ErrorActionPreference = "Stop"
$Base = "https://github.com/blue0x1/ps4-multiboot/releases/download/v1.5.0-beta.8"
$Arquivos = @(
    @{Nome="bzImage"; Pasta="data/linux/boot"; Hash="c820e78ecf171c4a4c8740f2c5c0540b4b8024e183ffa3655560ecda922ee2e8"},
    @{Nome="initramfs.cpio.gz"; Pasta="data/linux/boot"; Hash="515d1c3693e126b30772ac9d06bd33039df777047f9dc62b4254d19bd190b072"},
    @{Nome="bootargs.txt"; Pasta="data/linux/boot"; Hash="cf41a4660a40236219919625c62b409e4ba7b21a9a71dc13f2fbbab3919581f6"},
    @{Nome="linux-2048mb-14.02.bin"; Pasta="data/payloads"; Hash="c419959ad0b3d14cb4b73120f417cbca16d9b6796b9c7753d05f25ddc660337c"}
)
foreach ($a in $Arquivos) {
    $p = Join-Path $Destino $a.Pasta
    New-Item -ItemType Directory -Force -Path $p | Out-Null
    $out = Join-Path $p $a.Nome
    if (Test-Path $out) {
        if ((Get-FileHash -Algorithm SHA256 $out).Hash.ToLowerInvariant() -ne $a.Hash) { throw "Arquivo existente diferente: $out. Mova-o para backup." }
    } else {
        $tmp = "$out.part"
        try {
            Invoke-WebRequest -UseBasicParsing -Uri "$Base/$($a.Nome)" -OutFile $tmp
            if ((Get-FileHash -Algorithm SHA256 $tmp).Hash.ToLowerInvariant() -ne $a.Hash) { throw "SHA256 incorreto: $tmp" }
            Move-Item -LiteralPath $tmp -Destination $out
        } finally {
            if (Test-Path $tmp) { Remove-Item -LiteralPath $tmp }
        }
    }
    Write-Host "Verificado: $out"
}
Write-Host "Copie os arquivos para as pastas equivalentes no PS4 via FTP binario. Nao sobrescreva arquivos existentes sem backup."
