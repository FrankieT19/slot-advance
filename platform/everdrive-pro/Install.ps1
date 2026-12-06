param(
    [string]$CardRoot,
    [ValidateSet('Install','Restore','Verify')][string]$Action
)
$ErrorActionPreference='Stop'
trap {
    Write-Host ('Installer stopped: '+$_.Exception.Message) -ForegroundColor Red
    exit 1
}
if (!$CardRoot) {
    $cardLetter=(Read-Host 'SD card drive letter (for example E)').Trim().TrimEnd(':','\')
    if ($cardLetter -notmatch '^[A-Za-z]$') { throw 'Enter one drive letter.' }
    $CardRoot=$cardLetter+':\'
}
$CardRoot=(Resolve-Path -LiteralPath $CardRoot).Path
if (!$Action) {
    $choice=Read-Host 'I to install, R to restore, V to verify'
    $Action=switch ($choice.ToUpperInvariant()) {'I' {'Install'} 'R' {'Restore'} 'V' {'Verify'} default {throw 'Choose I, R or V.'}}
}
if (!(Test-Path -LiteralPath (Join-Path $CardRoot 'edgba') -PathType Container)) {
    throw "No EverDrive GBA Pro system folder was found at '$CardRoot\edgba'. Check the selected SD-card drive. Nothing was installed."
}
$profile=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'firmware-profile.json') -Raw | ConvertFrom-Json
$menu=Join-Path $CardRoot 'edgba\syscore\menu.dat'
$backup=Join-Path $CardRoot 'SLOTADV\original-menu.dat'
$payload=Join-Path $PSScriptRoot 'SD_CARD\SLOTADV\slot-pro.gba'
$hook=Join-Path $PSScriptRoot 'hook.bin'
function FileHash([string]$path) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { return $null }
    $stream=[IO.File]::OpenRead($path)
    $algorithm=[Security.Cryptography.SHA256]::Create()
    try { ([BitConverter]::ToString($algorithm.ComputeHash($stream))).Replace('-','').ToLowerInvariant() }
    finally { $stream.Dispose(); $algorithm.Dispose() }
}
function Write32([byte[]]$data,[int]$offset,[uint32]$value) {
    [BitConverter]::GetBytes($value).CopyTo($data,$offset)
}
function WriteThumbCall([byte[]]$data,[int]$offset,[int]$target) {
    $distance=$target-($offset+4)
    [BitConverter]::GetBytes([uint16](0xf000 -bor (($distance -shr 12) -band 0x7ff))).CopyTo($data,$offset)
    [BitConverter]::GetBytes([uint16](0xf800 -bor (($distance -shr 1) -band 0x7ff))).CopyTo($data,$offset+2)
}
if ($Action -eq 'Restore') {
    if (!(Test-Path -LiteralPath $backup) -or (FileHash $backup) -ne $profile.menu_sha256) {
        throw 'A verified original menu backup was not found.'
    }
    New-Item -ItemType Directory -Path (Split-Path -Parent $menu) -Force | Out-Null
    $temporary=$menu+'.slot-temp'
    Copy-Item -LiteralPath $backup -Destination $temporary
    if ((FileHash $temporary) -ne $profile.menu_sha256) { throw 'Restore verification failed.' }
    Move-Item -LiteralPath $temporary -Destination $menu -Force
    Write-Host 'Original EverDrive menu restored.'
    exit
}
if (!(Test-Path -LiteralPath $menu -PathType Leaf)) {
    $otherMenu=Join-Path $CardRoot 'edgba\menu.dat'
    if (Test-Path -LiteralPath $otherMenu -PathType Leaf) {
        throw "Found '$otherMenu', but this test build requires the Pro v26.1026 layout at '$menu'. Nothing was installed."
    }
    throw "The Pro menu file '$menu' is missing. This test build requires the v26.1026 system-file layout. Nothing was installed."
}
if ((FileHash $hook) -ne $profile.hook_sha256 -or (FileHash $payload) -ne $profile.payload_sha256) {
    throw 'Local test package verification failed. Extract the ZIP again.'
}
$original=if ((FileHash $menu) -eq $profile.menu_sha256) {$menu}
          elseif ((Test-Path -LiteralPath $backup) -and (FileHash $backup) -eq $profile.menu_sha256) {$backup}
          else {throw 'This local test requires the original Pro v26.1026 menu. The installed menu has not been changed.'}
$stock=[IO.File]::ReadAllBytes($original)
$bridge=[IO.File]::ReadAllBytes($hook)
foreach ($part in @(@($profile.entry_offset,$profile.entry_original),@($profile.browser_offset,$profile.browser_original))) {
    $actual=([BitConverter]::ToString($stock,[int]$part[0],4)).Replace('-','').ToLowerInvariant()
    if ($actual -ne $part[1]) { throw 'Stock menu patch location verification failed.' }
}
$patched=New-Object byte[] ([int]$profile.hook_offset+$bridge.Length)
$stock.CopyTo($patched,0)
$bridge.CopyTo($patched,[int]$profile.hook_offset)
# Stock CRT relocates the menu into EWRAM. Its unused header provides an
# absolute Thumb veneer, so the new code stays in cartridge ROM. Native main
# keeps its original boot mode in r5 across initialisation. Pass it in r0,
# rather than reserving undocumented work RAM or changing the stock CRT.
([byte[]]@(0x28,0x46,0x01,0x4b,0x18,0x47,0xc0,0x46)).CopyTo($patched,0xc4)
Write32 $patched 0xcc ([uint32]$profile.hook_address -bor 1)
WriteThumbCall $patched ([int]$profile.browser_offset) 0xc4
$sha=[Security.Cryptography.SHA256]::Create()
$patchedHash=([BitConverter]::ToString($sha.ComputeHash($patched))).Replace('-','').ToLowerInvariant()
if ($Action -eq 'Verify') {
    if ((FileHash $menu) -ne $patchedHash) { throw 'Patched SD menu verification failed.' }
    if ((FileHash (Join-Path $CardRoot 'SLOTADV\slot-pro.gba')) -ne $profile.payload_sha256) { throw 'SD payload verification failed.' }
    Write-Host 'SD menu and slot. advance payload verified.'
    exit
}
if ((FileHash $menu) -ne $profile.menu_sha256 -and (FileHash $menu) -ne $patchedHash) {
    throw 'The SD menu differs from both the supported original and this patch. Restore it before installing.'
}
New-Item -ItemType Directory -Path (Join-Path $CardRoot 'SLOTADV') -Force | Out-Null
if (!(Test-Path -LiteralPath $backup)) { Copy-Item -LiteralPath $menu -Destination $backup }
if ((FileHash $backup) -ne $profile.menu_sha256) { throw 'Original backup verification failed.' }
Copy-Item -LiteralPath $payload -Destination (Join-Path $CardRoot 'SLOTADV\slot-pro.gba')
if ((FileHash (Join-Path $CardRoot 'SLOTADV\slot-pro.gba')) -ne $profile.payload_sha256) { throw 'SD payload copy verification failed.' }
foreach ($folder in @('Games\GBA','Games\GB','Games\GBC','SYSTEM\SLOT')) {
    New-Item -ItemType Directory -Path (Join-Path $CardRoot $folder) -Force | Out-Null
}
$username=Join-Path $CardRoot 'USERNAME.TXT'
if (!(Test-Path -LiteralPath $username)) { [IO.File]::WriteAllBytes($username,[byte[]]@()) }
$temporary=$menu+'.slot-temp'
[IO.File]::WriteAllBytes($temporary,$patched)
if ((FileHash $temporary) -ne $patchedHash) { throw 'Patched menu copy verification failed.' }
Move-Item -LiteralPath $temporary -Destination $menu -Force
Write-Host 'slot. advance local test installed. Safely eject the SD card.'
