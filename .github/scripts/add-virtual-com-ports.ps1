# Adds two virtual COM ports, connected together, to a Windows machine of GitHub.
# Usage: add-virtual-com-ports.ps1 COM20 COM21
# Driver: https://com0com.sourceforge.net, not for your own computer: this script
# accepts its publisher without asking.
param([string]$A, [string]$B)
$ErrorActionPreference = 'Stop'
$url = 'https://downloads.sourceforge.net/project/com0com/com0com/3.0.0.0/com0com-3.0.0.0-i386-and-x64-signed.zip'
$sha256 = '6e5d4359865277430d4ae88c73fb7e648a0ed8e81aea5002478179cfcb0bb0e1'
$dir = Join-Path $env:RUNNER_TEMP 'com0com'

New-Item -ItemType Directory -Force $dir | Out-Null
Set-Location $dir
Invoke-WebRequest $url -OutFile com0com.zip -UserAgent 'Wget' -MaximumRetryCount 3 -RetryIntervalSec 5
if ((Get-FileHash com0com.zip -Algorithm SHA256).Hash -ne $sha256) { throw 'com0com.zip: unexpected content' }
7z x -y com0com.zip | Out-Null
7z x -y Setup_com0com_v3.0.0.0_W7_x64_signed.exe | Out-Null

# Without it, Windows asks whether to trust the publisher
$signature = Get-AuthenticodeSignature com0com.cat
Write-Host "$($signature.Status): $($signature.SignerCertificate.Subject)"
if ($signature.Status -ne 'Valid') { throw 'com0com.cat: invalid signature' }
Export-Certificate -Cert $signature.SignerCertificate -FilePath publisher.cer | Out-Null
Import-Certificate publisher.cer -CertStoreLocation Cert:\LocalMachine\TrustedPublisher | Out-Null

.\setupc.exe --silent install "PortName=$A" "PortName=$B"
if ($LASTEXITCODE -ne 0) { throw "setupc: error $LASTEXITCODE" }
.\setupc.exe list

# The driver may be installed without being accepted by Windows: open both ports
foreach ($i in 1..20) {
  $ports = [System.IO.Ports.SerialPort]::GetPortNames()
  if ($ports -contains $A -and $ports -contains $B) { break }
  Start-Sleep 1
}
$p = [System.IO.Ports.SerialPort]::new($A); $q = [System.IO.Ports.SerialPort]::new($B)
$q.ReadTimeout = 2000
$p.Open(); $q.Open()
$p.WriteLine('hello')
if ($q.ReadLine() -ne 'hello') { throw 'The two ports are not connected' }
$p.Close(); $q.Close()
Write-Host "$A and $B are connected"
"MODBUSPP_TEST_PORTS=$A,$B" >> $env:GITHUB_ENV
