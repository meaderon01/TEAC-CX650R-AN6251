# TEAC CX-650R Rev A1 only. Install on a new dedicated MCU or upgrade an exact A1 v1.1 / v1.2 release.
# Tested Nano profile for Arduino AVR Boards. No downloads or forced signatures.
[CmdletBinding()]
param([string]$Port, [switch]$CheckOnly, [string]$AvrdudePath)
$ErrorActionPreference='Stop'
$expectedHex='5fe70ab76277d17875284602d2d92637d3d5cca409321b5a81399e6ff17ac746'
$expectedFlash='7db45bcded5ec1d260bc0bc156e19d61d51360b720f1d11964b54ed4cd85ce35'
$v11Flash='dea37ba7de24f719abfa607c663208b33b47e0c6a0cc45ea418d2bd8ccb44d94'
$v12Flash='5bc1f75804585c8d7cdd289d10fc14c90df1f65b65ca55614db834e3e91fbd4e'

function Invoke-NanoIsp([string[]]$Operations) {
    & $exe -C $cfg -c $driver -P $Port -b 19200 -p m32u4 @extra @Operations
    if($LASTEXITCODE -ne 0){throw "AVRDUDE failed (exit $LASTEXITCODE). See first error above."}
}
function Read-IspByte([string]$File) {
    $b=[IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $File).Path)
    if($b.Length -ne 1){throw "Invalid readback length in $File"}
    return [int]$b[0]
}
function Get-AioState([string]$Prefix) {
    $items=@('-n','-U',"signature:r:${Prefix}-chip.bin:r")
    foreach($m in @('lfuse','hfuse','efuse','lock')){$items+=@('-U',"${m}:r:${Prefix}-$m.bin:r")}
    Invoke-NanoIsp $items
    $chip=[BitConverter]::ToString([IO.File]::ReadAllBytes((Join-Path $work "$Prefix-chip.bin")))
    if($chip -ne '1E-95-87'){throw "Wrong target ($chip). Expected ATmega32U4."}
    $lo=Read-IspByte "$Prefix-lfuse.bin"
    $hi=Read-IspByte "$Prefix-hfuse.bin"
    $ext=Read-IspByte "$Prefix-efuse.bin"
    $lock=Read-IspByte "$Prefix-lock.bin"
    $msg='Chip {0} | L {1:X2} | H {2:X2} | E {3:X2} | lock {4:X2}' -f $chip,$lo,$hi,$ext,$lock
    Write-Host "$Prefix - $msg"
    Set-Content -LiteralPath "$Prefix.txt" -Value $msg -Encoding Ascii
    if(($lock -band 3) -ne 3){throw 'Chip access restricted. Refusing to erase.'}
    if(($hi -band 32) -ne 0){throw 'Unexpected SPIEN readback. Check the target.'}
    $script:currentState=$msg
    $script:configured=($lo -eq 255 -and $hi -eq 217 -and ($ext -band 15) -eq 8)
}
function Read-AioSnapshot([string]$Prefix) {
    Invoke-NanoIsp @('-n','-U',"flash:r:${Prefix}.bin:r",'-U',"eeprom:r:${Prefix}-eeprom.bin:r")
    Read-AioEeprom $Prefix -Captured
    $b=[IO.File]::ReadAllBytes((Resolve-Path -LiteralPath "$Prefix.bin").Path)
    # Older AVRDUDE can trim all trailing FF bytes, including a completely blank part.
    if($b.Length -gt 32768 -or ($modern -and $b.Length -ne 32768)){throw 'Invalid flash read length.'}
    $full=New-Object byte[] 32768
    [Array]::Copy($b,$full,$b.Length)
    for($i=$b.Length;$i -lt 32768;$i++){$full[$i]=255}
    $path=Join-Path $work "$Prefix-full.bin"
    [IO.File]::WriteAllBytes($path,$full)
    $script:flashHash=(Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash
    $script:emptyApp=$true
    for($i=0;$i -lt 28672;$i++){if($full[$i] -ne 255){$script:emptyApp=$false;break}}
}
function Read-AioEeprom([string]$Prefix,[switch]$Captured) {
    $name="$Prefix-eeprom.bin"
    if(!$Captured){Invoke-NanoIsp @('-n','-U',"eeprom:r:${name}:r")}
    $file=Join-Path $work $name
    $bytes=[IO.File]::ReadAllBytes($file)
    if($bytes.Length -ne 1024){throw "Expected a 1024-byte EEPROM read. Received $($bytes.Length) bytes."}
    $script:eepromHash=(Get-FileHash -Algorithm SHA256 -LiteralPath $file).Hash
    $script:eepromClean=($null -eq ($bytes | Where-Object {$_ -ne 255} | Select-Object -First 1))
    Set-Content -LiteralPath "$Prefix-eeprom.sha256" -Value "$script:eepromHash  $name" -Encoding Ascii
}
function Start-AioInstall {
    Write-Host 'Dedicated CX-650R Rev A1 only. Remove from deck. JP1 RUN and JP2 REC OPEN.'
    Write-Host 'Check the 16 MHz crystal and stable 5 V. Nano USB must be the sole power source.'
    Write-Host 'Set TIMER to OFF before installation. TIMER REC can record on every cold start with JP2 fitted and a writable side.'
    $image=Join-Path $PSScriptRoot 'TEAC6251_v13.hex'
    if((Get-FileHash -LiteralPath $image -Algorithm SHA256).Hash -ne $expectedHex){throw 'Damaged or incorrect HEX.'}
    $exe=$AvrdudePath
    if(!$exe -and $env:LOCALAPPDATA){
        $loc=Join-Path $env:LOCALAPPDATA 'Arduino15/packages/arduino/tools/avrdude'
        if(Test-Path -LiteralPath $loc){
            foreach($d in (Get-ChildItem -Directory -LiteralPath $loc | Sort-Object Name -Descending)){
                $app=Join-Path $d.FullName 'bin/avrdude.exe'
                if((Test-Path -LiteralPath $app) -and (Test-Path -LiteralPath (Join-Path $d.FullName 'etc/avrdude.conf'))){$exe=$app;break}
            }
        }
    }
    if(!$exe){$exe=(Read-Host 'Full path to Arduino AVR Boards avrdude.exe').Trim().Trim('"')}
    $exe=(Resolve-Path -LiteralPath $exe).Path
    $cfg=Join-Path (Split-Path (Split-Path $exe -Parent) -Parent) 'etc/avrdude.conf'
    if(!(Test-Path -LiteralPath $cfg)){throw "Missing matching config $cfg"}
    $modern=Select-String -LiteralPath $cfg -Pattern '^\s*id\s*=\s*"arduino_as_isp"' -Quiet
    if($modern){$driver='arduino_as_isp';$extra=@('-N','-A')}
    else{$driver='stk500v1';$extra=@('-u')}
    Write-Host "Using $exe with $driver"
    if(!$Port){$Port=(Read-Host 'Nano port, for example COM5').Trim()}
    if($Port -notmatch '^COM[1-9][0-9]*$'){throw 'Invalid COM port.'}
    $Port=$Port.ToUpperInvariant()
    $work=Join-Path $PSScriptRoot ('Readback-'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
    $null=New-Item -ItemType Directory -Path $work
    Push-Location -LiteralPath $work
    try {
        Write-Host "Reading $Port. Keep board connected. Files in $work"
        Get-AioState 'before'
        $saved=$script:currentState
        Read-AioSnapshot 'original'
        $original=$script:flashHash
        $savedEeprom=$script:eepromHash
        Write-Host '1024-byte EEPROM snapshot saved as original-eeprom.bin. No restore is required.'
        if($original -eq $expectedFlash -and $script:configured){
            Write-Host 'Already verified. v1.3 flash, fuses and blank boot region match. No programmer writes.'
            if(!$script:eepromClean){Write-Host 'EEPROM is not blank. v1.3 does not use EEPROM.'}
            return
        }
        if($original -eq $v11Flash){
            Write-Host 'Exact existing v1.1 image detected. Upgrade to v1.3 available.'
        } elseif($original -eq $v12Flash){
            Write-Host 'Exact existing v1.2 image detected. Upgrade to v1.3 available.'
        } elseif($original -eq $expectedFlash){
            Write-Host 'v1.3 image detected with differing fuse settings.'
        } elseif($script:emptyApp){
            Write-Host 'Blank lower 28 KiB. A factory image may occupy the boot area.'
        } else {
            throw 'Unknown existing application. No erase requested.'
        }
        if($CheckOnly){Write-Host 'CHECK OK - target recognized. No erase, flash or fuse writes.';return}
        Write-Host 'ERASE removes any bootloader and application, and clears all EEPROM data.'
        Write-Host 'The target must have a working 16 MHz crystal. Programming will set fuses FF D9 F8.'
        if((Read-Host 'Type ERASE to install, or press Enter to cancel') -cne 'ERASE'){
            Write-Host 'Canceled. No writes.';return
        }
        Copy-Item -LiteralPath $image -Destination 'app.hex'
        if((Get-FileHash -LiteralPath 'app.hex' -Algorithm SHA256).Hash -ne $expectedHex){throw 'Image changed.'}
        Get-AioState 'recheck'
        Read-AioSnapshot 'recheck'
        if($saved -ne $script:currentState -or $original -ne $script:flashHash -or $savedEeprom -ne $script:eepromHash){throw 'Target changed. No erase requested.'}
        Write-Host 'Erasing and programming. Do not disconnect until all checks finish.'
        Invoke-NanoIsp @('-e','-U','efuse:w:0xF8:m','-U','hfuse:w:0xD9:m','-U','lfuse:w:0xFF:m')
        Get-AioState 'configured'
        if(!$script:configured){throw 'Incorrect fuses. Do not install the board.'}
        # EESAVE on the incoming MCU may have preserved EEPROM during the first erase.
        # High fuse D9 leaves EESAVE unprogrammed. Confirm clean bytes before deploying any code.
        Read-AioEeprom 'erased'
        if(!$script:eepromClean){
            Write-Host 'Original EEPROM was retained. Erasing again with EESAVE disabled.'
            Invoke-NanoIsp @('-e')
            Read-AioEeprom 'cleared'
            if(!$script:eepromClean){throw 'EEPROM did not clear. Application not written.'}
        }
        Invoke-NanoIsp @('-D','-U','flash:w:app.hex:i')
        Invoke-NanoIsp @('-n','-U','flash:v:app.hex:i')
        Get-AioState 'after'
        Read-AioSnapshot 'after'
        Add-Content -LiteralPath 'after.txt' -Value "Full flash $script:flashHash" -Encoding Ascii
        if(!$script:configured -or $script:flashHash -ne $expectedFlash){throw 'Final readback mismatch.'}
        if(!$script:eepromClean){throw 'EEPROM no longer blank. Leave JP2 open and keep out of deck.'}
        Write-Host 'PASS - v1.3, blank boot region, clean EEPROM and direct-start fuses verified.'
        Write-Host 'Remove Nano USB first, then all J2 wires. Leave JP1 and JP2 OPEN for initial checks.'
    } finally {Pop-Location}
}
try {Start-AioInstall} catch {
    Write-Host "STOP - $($_.Exception.Message)" -ForegroundColor Red
    Write-Host 'Keep the PCB out of the deck. Never force a signature match. Review the first error.'
    exit 1
}
