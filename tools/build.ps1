param([Parameter(Mandatory)][ValidateSet('app','test','art','analyze','inspect','preview','probe','display','start-check','scenarios','atlas','codec','export','mac-core','cache','followup','raster','ownership')][string]$Mode)
$ErrorActionPreference='Stop'
Push-Location (Resolve-Path "$PSScriptRoot\..")
try {
 # A direct .cmd call may report a zero exit from the outer command processor.
 # The target is allowlisted. CALL propagates the code from the batch frame.
 $output=cmd.exe /d /c call .\tools\msvc.cmd $Mode 2>&1
 $rc=$LASTEXITCODE
 $output
 if($rc -ne 0 -or $output -match '(^FAIL |error (C|LNK|RC)[0-9]+|verification failed)'){throw "Failed $Mode (exit $rc)"}
 if($Mode -eq 'art'){ & "$PSScriptRoot\repack.ps1" }
 if($Mode -eq 'test' -and ($output -notcontains 'failures=0' -or @($output -match '^PASS ').Count -lt 214)){throw 'Incomplete test results'}
 if($Mode -eq 'cache' -and ($output -cnotcontains 'failures=0' -or @($output -cmatch '^reference ').Count -ne 8 -or @($output -cmatch '^limit_MiB=').Count -ne 16)){throw 'Cache results incomplete'}
 if($Mode -eq 'mac-core' -and ($output -notcontains 'shared-checks=89 failures=0' -or @($output -match '^PASS ').Count -lt 89)){throw 'Incomplete Mac model tests'}
 if($Mode -eq 'atlas' -and $output -notcontains 'PASS decoded animation count'){throw 'Incomplete atlas results'}
}finally{Pop-Location}
