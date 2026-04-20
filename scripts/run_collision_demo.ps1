$ErrorActionPreference = "Stop"

$busPort = 9002
$outDir = "scenarios_result/collision"

New-Item -ItemType Directory -Force -Path $outDir | Out-Null
Remove-Item "$outDir\\*.log" -Force -ErrorAction SilentlyContinue

$bus = Start-Process -FilePath .\bus.exe -ArgumentList $busPort,"$outDir/bus.log" -PassThru
Start-Sleep -Seconds 1

$s3 = Start-Process -FilePath .\station.exe -ArgumentList "3","9123","127.0.0.1",$busPort,"scenarios/collision/station3.txt","$outDir/station3.log" -PassThru

Start-Sleep -Seconds 1

$s1 = Start-Process -FilePath .\station.exe -ArgumentList "1","9121","127.0.0.1",$busPort,"scenarios/collision/station1.txt","$outDir/station1.log" -PassThru
$s2 = Start-Process -FilePath .\station.exe -ArgumentList "2","9122","127.0.0.1",$busPort,"scenarios/collision/station2.txt","$outDir/station2.log" -PassThru

Wait-Process -Id $s1.Id,$s2.Id,$s3.Id -Timeout 20

if (-not $bus.HasExited) {
    Stop-Process -Id $bus.Id -Force
}

Write-Host "Collision scenario completed. Logs are in $outDir"
