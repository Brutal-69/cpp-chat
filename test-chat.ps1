$ErrorActionPreference = 'Stop'

$projectDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$chatExe = Join-Path $projectDir 'chat.exe'
if (-not (Test-Path $chatExe)) {
    throw 'chat.exe was not found. Build the app first using the README command.'
}

$listener = [System.Net.Sockets.TcpListener]::new([System.Net.IPAddress]::Loopback, 0)
$listener.Start()
$port = $listener.LocalEndpoint.Port
$listener.Stop()

$tempDir = Join-Path $projectDir '.chat-test-temp'
New-Item -ItemType Directory -Force -Path $tempDir | Out-Null
$stdoutPath = Join-Path $tempDir 'server.out.log'
$stderrPath = Join-Path $tempDir 'server.err.log'
$server = $null
$clients = [System.Collections.Generic.List[object]]::new()

function Connect-TestClient([int]$TargetPort, [System.Collections.Generic.List[object]]$AllClients) {
    for ($attempt = 0; $attempt -lt 30; $attempt++) {
        $client = [System.Net.Sockets.TcpClient]::new()
        $client.ReceiveTimeout = 4000
        try {
            $client.Connect('127.0.0.1', $TargetPort)
            $AllClients.Add($client)
            $reader = [System.IO.StreamReader]::new($client.GetStream())
            $writer = [System.IO.StreamWriter]::new($client.GetStream())
            $writer.NewLine = "`r`n"
            $writer.AutoFlush = $true
            return @{ Client = $client; Reader = $reader; Writer = $writer }
        } catch {
            $client.Close()
            Start-Sleep -Milliseconds 100
        }
    }
    throw "Could not connect to the chat server on port $TargetPort."
}

function Assert-Check([string]$Name, [bool]$Passed) {
    if (-not $Passed) {
        throw "FAIL: $Name"
    }
    Write-Output "PASS: $Name"
}

try {
    $server = Start-Process -FilePath $chatExe `
        -ArgumentList @('server', [string]$port) `
        -WorkingDirectory $projectDir `
        -WindowStyle Hidden `
        -RedirectStandardOutput $stdoutPath `
        -RedirectStandardError $stderrPath `
        -PassThru

    $clientA = Connect-TestClient $port $clients
    $welcomeA = $clientA.Reader.ReadLine()
    $clientB = Connect-TestClient $port $clients
    $welcomeB = $clientB.Reader.ReadLine()
    $joinNotice = $clientA.Reader.ReadLine()

    $clientA.Writer.WriteLine('hello from A')
    $echoA = $clientA.Reader.ReadLine()
    $messageB = $clientB.Reader.ReadLine()

    $clientA.Writer.WriteLine('/name Alice')
    $renameA = $clientA.Reader.ReadLine()
    $renameB = $clientB.Reader.ReadLine()

    $clientA.Writer.WriteLine('renamed message')
    $namedEchoA = $clientA.Reader.ReadLine()
    $namedMessageB = $clientB.Reader.ReadLine()

    $clientA.Writer.WriteLine('/quit')
    $leaveNotice = $clientB.Reader.ReadLine()

    Assert-Check 'both clients receive a welcome' ($welcomeA.StartsWith('Welcome') -and $welcomeB.StartsWith('Welcome'))
    Assert-Check 'new client join is broadcast' ($joinNotice.Contains('joined'))
    Assert-Check 'chat message reaches both clients' ($echoA -eq '[Guest1] hello from A' -and $messageB -eq '[Guest1] hello from A')
    Assert-Check 'rename confirmation reaches sender' ($renameA -eq '[server] name changed to Alice')
    Assert-Check 'rename is broadcast to other clients' ($renameB -eq '[server] Guest1 is now Alice')
    Assert-Check 'renamed message reaches both clients' ($namedEchoA -eq '[Alice] renamed message' -and $namedMessageB -eq '[Alice] renamed message')
    Assert-Check 'disconnect is broadcast' ($leaveNotice -eq '[server] Alice left')
} finally {
    foreach ($client in $clients) {
        try { $client.Close() } catch { }
    }
    if ($server -and -not $server.HasExited) {
        Stop-Process -Id $server.Id -Force
    }
    Remove-Item -LiteralPath $tempDir -Recurse -Force -ErrorAction SilentlyContinue
}
