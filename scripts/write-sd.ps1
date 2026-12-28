# SPDX-License-Identifier: MIT
# Write an image to an SD card and verify it by reading it back. ERASES THE CARD. Needs PowerShell 7 as administrator.
# Generalised from the version used in session 1; this parameterised version has not been run yet.
# Find the values with Get-Disk. Name and size must match, so a wrong disk number is refused.
param(
  [Parameter(Mandatory)][int]$DiskNumber,
  [Parameter(Mandatory)][string]$DiskName,
  [Parameter(Mandatory)][long]$DiskSize,
  [Parameter(Mandatory)][string]$Image,
  [Parameter(Mandatory)][string]$Md5
)
$ErrorActionPreference = 'Stop'
$d = Get-Disk -Number $DiskNumber
if ($d.FriendlyName -ne $DiskName -or $d.Size -ne $DiskSize -or $d.BusType -notin 'USB', 'SD' -or $d.IsBoot -or $d.IsSystem) { throw "Disk $DiskNumber is not the expected card" }
if ((Get-FileHash $Image -Algorithm MD5).Hash -ne $Md5) { throw 'Image checksum mismatch' }
if ((Read-Host "Erase disk $DiskNumber ($DiskName, $([math]::Round($DiskSize/1GB,1)) GB)? Type ERASE") -cne 'ERASE') { throw 'Cancelled' }
if ($d.PartitionStyle -ne 'RAW') { Clear-Disk -Number $DiskNumber -RemoveData -RemoveOEM -Confirm:$false }
$in = [IO.File]::OpenRead((Resolve-Path $Image).ProviderPath); $len = $in.Length; $c = 4MB
if ($len % 512 -or $len -lt $c -or $len -gt $DiskSize) { throw 'Unexpected image size' }
$o = [IO.FileStream]::new("\\.\PhysicalDrive$DiskNumber", 'Open', 'ReadWrite', 'ReadWrite', 1)
try {
  # The first block holds the partition table: write it last, so Windows doesn't mount the card halfway.
  $first = New-Object byte[] $c; $in.ReadExactly($first, 0, $c)
  $buf = New-Object byte[] $c; $pos = [long]$c; [void]$o.Seek($pos, 'Begin')
  while ($pos -lt $len) { $n = [int][Math]::Min($c, $len - $pos); $in.ReadExactly($buf, 0, $n); $o.Write($buf, 0, $n); $pos += $n }
  [void]$o.Seek(0, 'Begin'); $o.Write($first, 0, $c); $o.Flush($true)
  $h = [Security.Cryptography.MD5]::Create(); [void]$o.Seek(0, 'Begin'); $pos = [long]0
  while ($pos -lt $len) { $n = [int][Math]::Min($c, $len - $pos); $o.ReadExactly($buf, 0, $n); [void]$h.TransformBlock($buf, 0, $n, $null, 0); $pos += $n }
  [void]$h.TransformFinalBlock($buf, 0, 0)
  if ([Convert]::ToHexString($h.Hash) -ne $Md5) { throw 'Verification failed: do not use this card' }
  'Written and verified'
} finally { $o.Close(); $in.Close() }
