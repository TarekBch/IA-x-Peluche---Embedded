param(
    [string]$Port = "COM4",
    [int]$Baud = 115200,
    [string]$Output = "recording.wav",
    [int]$TimeoutSeconds = 30
)

$serial = [System.IO.Ports.SerialPort]::new($Port, $Baud)
$serial.ReadTimeout = 1000
$serial.WriteTimeout = 1000
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$serial.Open()

try {
    $serial.DiscardInBuffer()

    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    $capturing = $false
    $base64 = [System.Text.StringBuilder]::new()
    $nextRequest = Get-Date

    while ((Get-Date) -lt $deadline) {
        if (-not $capturing -and (Get-Date) -ge $nextRequest) {
            $serial.Write("D")
            $nextRequest = (Get-Date).AddSeconds(1)
        }

        try {
            $line = $serial.ReadLine().Trim()
        } catch {
            continue
        }

        if ($line.StartsWith("DOWNLOAD_BEGIN")) {
            $capturing = $true
            continue
        }

        if ($line -eq "DOWNLOAD_END") {
            $bytes = [Convert]::FromBase64String($base64.ToString())
            [System.IO.File]::WriteAllBytes($Output, $bytes)
            Write-Host "Saved $Output ($($bytes.Length) bytes)"
            exit 0
        }

        if ($line.StartsWith("DOWNLOAD_ERROR")) {
            throw $line
        }

        if ($capturing -and $line.Length -gt 0) {
            [void]$base64.Append($line)
        }
    }

    throw "Timed out waiting for recording download"
} finally {
    $serial.Close()
}
