param(
    [string]$ProcessName = "vision-workbench",
    [int]$Seconds = 10,
    [int]$IntervalMs = 200
)

$deadline = (Get-Date).AddSeconds($Seconds)
$samples = @()
$found = $false

Write-Host "Sampling '$ProcessName' for $Seconds seconds."
Write-Host "Open an image first, then click Recognize within this window."
Write-Host ""

$all = Get-Process -Name $ProcessName -ErrorAction SilentlyContinue | Where-Object { $_.Threads.Count -gt 0 }
if ($all.Count -gt 1) {
    Write-Host "Warning: $($all.Count) instances found; sampling the one with the largest working set."
    Write-Host ""
}

while ((Get-Date) -lt $deadline) {
    $p = Get-Process -Name $ProcessName -ErrorAction SilentlyContinue |
         Where-Object { $_.Threads.Count -gt 0 } |
         Sort-Object WorkingSet64 -Descending |
         Select-Object -First 1
    if ($p) {
        $found = $true
        $privateMb = $p.PrivateMemorySize64 / 1MB
        $workingMb = $p.WorkingSet64 / 1MB
        $samples += [pscustomobject]@{
            Threads   = $p.Threads.Count
            Handles   = $p.HandleCount
            PrivateMb = $privateMb
        }
        '{0:HH:mm:ss.fff}  pid={1,5}  threads={2,3}  handles={3,4}  private={4,8:N1} MB  workingSet={5,8:N1} MB  responding={6}' -f `
            (Get-Date), $p.Id, $p.Threads.Count, $p.HandleCount, $privateMb, $workingMb, $p.Responding
    }
    else {
        '{0:HH:mm:ss.fff}  {1} not running' -f (Get-Date), $ProcessName
    }
    Start-Sleep -Milliseconds $IntervalMs
}

if (-not $found) {
    Write-Host ""
    Write-Host "Process '$ProcessName' was not found. Start the app first, then run this script."
    exit 1
}

Write-Host ""
Write-Host "Summary:"
$samples | Measure-Object Threads -Minimum -Maximum -Average |
    ForEach-Object { '  threads : min={0} max={1} avg={2:N2}' -f $_.Minimum, $_.Maximum, $_.Average }
$samples | Measure-Object Handles -Minimum -Maximum -Average |
    ForEach-Object { '  handles : min={0} max={1} avg={2:N1}' -f $_.Minimum, $_.Maximum, $_.Average }
$samples | Measure-Object PrivateMb -Minimum -Maximum -Average |
    ForEach-Object { '  private : min={0:N1} MB max={1:N1} MB avg={2:N1} MB' -f $_.Minimum, $_.Maximum, $_.Average }
