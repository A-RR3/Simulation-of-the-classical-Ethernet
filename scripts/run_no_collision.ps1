$ErrorActionPreference = "Stop"

$busPort = 9001
$outDir = "scenarios_result/no_collision"

New-Item -ItemType Directory -Force -Path $outDir | Out-Null
Remove-Item "$outDir\\*.log" -Force -ErrorAction SilentlyContinue

$bus = Start-Process -FilePath .\bus.exe -ArgumentList $busPort,"$outDir/bus.log" -PassThru
Start-Sleep -Seconds 1

$s2 = Start-Process -FilePath .\station.exe -ArgumentList "2","9112","127.0.0.1",$busPort,"scenarios/no_collision/station2.txt","$outDir/station2.log" -PassThru
$s3 = Start-Process -FilePath .\station.exe -ArgumentList "3","9113","127.0.0.1",$busPort,"scenarios/no_collision/station3.txt","$outDir/station3.log" -PassThru

Start-Sleep -Seconds 1

$s1 = Start-Process -FilePath .\station.exe -ArgumentList "1","9111","127.0.0.1",$busPort,"scenarios/no_collision/station1.txt","$outDir/station1.log" -PassThru

Wait-Process -Id $s1.Id,$s2.Id,$s3.Id -Timeout 20

if (-not $bus.HasExited) {
    Stop-Process -Id $bus.Id -Force
}

Write-Host "No-collision scenario completed. Logs are in $outDir"
