$ErrorActionPreference = "Stop"

Write-Host ""
Write-Host "==============================================="
Write-Host "       IITM CAMPUS - ORS MATRIX ROUTER"
Write-Host "==============================================="
Write-Host ""

$root = $PSScriptRoot

$envFile   = Join-Path $root ".env"
$coordFile = Join-Path $root "data\coordinates_final.txt"
$connFile  = Join-Path $root "data\connections_final.txt"
$outFile   = Join-Path $root "data\edges.txt"

# ------------------------------------------------------------
# CHECK FILES
# ------------------------------------------------------------

if (-not (Test-Path $envFile)) {
    Write-Host "ERROR: .env not found."
    exit 1
}

if (-not (Test-Path $coordFile)) {
    Write-Host "ERROR: coordinates_final.txt not found."
    exit 1
}

if (-not (Test-Path $connFile)) {
    Write-Host "ERROR: connections_final.txt not found."
    exit 1
}

# ------------------------------------------------------------
# API KEY
# ------------------------------------------------------------

$apiLine = Get-Content $envFile |
    Where-Object { $_.Trim() -match "^ORS_API_KEY=" } |
    Select-Object -First 1

if (-not $apiLine) {
    Write-Host "ERROR: ORS_API_KEY missing."
    exit 1
}

$apiKey = ($apiLine -split "=",2)[1].Trim()

if ([string]::IsNullOrWhiteSpace($apiKey)) {
    Write-Host "ERROR: API key is empty."
    exit 1
}

Write-Host "API key loaded."

# ------------------------------------------------------------
# LOAD COORDINATES
# Format:
# ID|Latitude|Longitude
# ------------------------------------------------------------

$coords = @{}

foreach ($line in Get-Content $coordFile) {

    $line = $line.Trim()

    if (!$line -or $line.StartsWith("#")) {
        continue
    }

    $p = $line.Split("|")

    if ($p.Count -lt 3) {
        continue
    }

    $id  = [int]$p[0]
    $lat = [double]$p[1]
    $lon = [double]$p[2]

    $coords[$id] = @{
        Lat = $lat
        Lon = $lon
    }
}

Write-Host "Coordinates loaded: $($coords.Count)"

# ------------------------------------------------------------
# LOAD CONNECTIONS
# ------------------------------------------------------------

$connections = @()

foreach ($line in Get-Content $connFile) {

    $line = $line.Trim()

    if (!$line -or $line.StartsWith("#")) {
        continue
    }

    $p = $line.Split("|")

    if ($p.Count -lt 2) {
        continue
    }

    $connections += [PSCustomObject]@{
        A = [int]$p[0]
        B = [int]$p[1]
    }
}

Write-Host "Connections loaded: $($connections.Count)"

# ------------------------------------------------------------
# CHECK COORDINATES
# ------------------------------------------------------------

foreach ($edge in $connections) {

    if (!$coords.ContainsKey($edge.A)) {
        Write-Host "ERROR: Missing coordinate for $($edge.A)"
        exit 1
    }

    if (!$coords.ContainsKey($edge.B)) {
        Write-Host "ERROR: Missing coordinate for $($edge.B)"
        exit 1
    }
}

Write-Host "Coordinate check: PASSED"
Write-Host ""

# ------------------------------------------------------------
# CREATE GROUPS
# ------------------------------------------------------------

$nodeIds = @($coords.Keys | Sort-Object)

$groupSize = 24
$groups = @()

for ($i = 0; $i -lt $nodeIds.Count; $i += $groupSize) {

    $end = [Math]::Min(
        $i + $groupSize - 1,
        $nodeIds.Count - 1
    )

    $groups += ,@($nodeIds[$i..$end])
}

Write-Host "Node groups: $($groups.Count)"

# ------------------------------------------------------------
# ORS MATRIX API
# ------------------------------------------------------------

$orsUrl =
    "https://api.openrouteservice.org/v2/matrix/foot-walking"

# Store distances
$distances = @{}

$requestNumber = 0

# ------------------------------------------------------------
# MATRIX REQUESTS
# ------------------------------------------------------------

for ($gi = 0; $gi -lt $groups.Count; $gi++) {

    for ($gj = $gi; $gj -lt $groups.Count; $gj++) {

        $requestNumber++

        $sourceGroup = $groups[$gi]
        $destGroup   = $groups[$gj]

        Write-Host ""
        Write-Host "-----------------------------------------------"
        Write-Host "Matrix request $requestNumber"
        Write-Host "Group $($gi + 1) -> Group $($gj + 1)"
        Write-Host "Sources: $($sourceGroup.Count)"
        Write-Host "Destinations: $($destGroup.Count)"
        Write-Host "-----------------------------------------------"

        # ----------------------------------------------------
        # BUILD UNIQUE LOCATIONS
        #
        # VERY IMPORTANT:
        # Use ",@(...)" so PowerShell keeps each
        # [longitude,latitude] pair as a nested array.
        # ----------------------------------------------------

        $locations = @()
        $index = @{}

        foreach ($id in $sourceGroup) {

            $index[$id] = $locations.Count

            $locations += ,@(
                [double]$coords[$id].Lon,
                [double]$coords[$id].Lat
            )
        }

        foreach ($id in $destGroup) {

            if (!$index.ContainsKey($id)) {

                $index[$id] = $locations.Count

                $locations += ,@(
                    [double]$coords[$id].Lon,
                    [double]$coords[$id].Lat
                )
            }
        }

        # ----------------------------------------------------
        # SOURCE INDICES
        # ----------------------------------------------------

        $sources = @()

        foreach ($id in $sourceGroup) {
            $sources += [int]$index[$id]
        }

        # ----------------------------------------------------
        # DESTINATION INDICES
        # ----------------------------------------------------

        $destinations = @()

        foreach ($id in $destGroup) {
            $destinations += [int]$index[$id]
        }

        # ----------------------------------------------------
        # BODY
        # ----------------------------------------------------

        $bodyObject = @{
            locations    = $locations
            sources      = $sources
            destinations = $destinations
            metrics      = @("distance")
            units        = "m"
        }

        $body = $bodyObject |
            ConvertTo-Json -Depth 20 -Compress

        # ----------------------------------------------------
        # DEBUG: SHOW FIRST REQUEST FORMAT
        # ----------------------------------------------------

        if ($requestNumber -eq 1) {

            Write-Host ""
            Write-Host "Checking ORS request format..."

            Write-Host "First coordinate:"
            Write-Host (
                ($locations[0] | ConvertTo-Json -Compress)
            )

            Write-Host ""
        }

        # ----------------------------------------------------
        # SEND REQUEST
        # ----------------------------------------------------

        $done = $false

        for ($attempt = 1; $attempt -le 3; $attempt++) {

            try {

                Write-Host "Sending request (attempt $attempt)..."

                $response = Invoke-RestMethod `
                    -Uri $orsUrl `
                    -Method Post `
                    -Headers @{
                        Authorization = $apiKey
                        Accept = "application/json"
                    } `
                    -ContentType "application/json" `
                    -Body $body

                if (!$response.distances) {
                    throw "ORS returned no distance matrix."
                }

                # ------------------------------------------------
                # STORE MATRIX RESULTS
                # ------------------------------------------------

                for ($r = 0; $r -lt $sourceGroup.Count; $r++) {

                    $sourceId = $sourceGroup[$r]

                    for ($c = 0; $c -lt $destGroup.Count; $c++) {

                        $destId = $destGroup[$c]

                        $distance =
                            $response.distances[$r][$c]

                        if ($null -eq $distance) {
                            continue
                        }

                        $distance =
                            [math]::Round(
                                [double]$distance,
                                2
                            )

                        $distances["$sourceId|$destId"] =
                            $distance

                        # Graph is undirected
                        $distances["$destId|$sourceId"] =
                            $distance
                    }
                }

                Write-Host "SUCCESS."

                $done = $true
                break
            }
            catch {

                Write-Host ""
                Write-Host "FAILED:"
                Write-Host $_.Exception.Message
                Write-Host ""

                if ($attempt -lt 3) {

                    Write-Host "Waiting 15 seconds..."
                    Start-Sleep -Seconds 15
                }
            }
        }

        if (!$done) {

            Write-Host ""
            Write-Host "ERROR: Matrix request failed."
            Write-Host "Stopping."
            exit 1
        }

        Start-Sleep -Seconds 3
    }
}

# ------------------------------------------------------------
# WRITE EDGES
# ------------------------------------------------------------

"# source_id|destination_id|distance_m" |
    Set-Content $outFile -Encoding UTF8

$written = 0
$missing = 0

foreach ($edge in $connections) {

    $key = "$($edge.A)|$($edge.B)"

    if ($distances.ContainsKey($key)) {

        "$($edge.A)|$($edge.B)|$($distances[$key])" |
            Add-Content $outFile -Encoding UTF8

        $written++
    }
    else {

        Write-Host "NO ROUTE: $key"
        $missing++
    }
}

# ------------------------------------------------------------
# FINAL
# ------------------------------------------------------------

Write-Host ""
Write-Host "================================================"
Write-Host "                    DONE"
Write-Host "================================================"
Write-Host ""
Write-Host "Coordinates       : $($coords.Count)"
Write-Host "Connections       : $($connections.Count)"
Write-Host "Edges written     : $written"
Write-Host "Missing distances : $missing"
Write-Host ""
Write-Host "Output:"
Write-Host $outFile
Write-Host ""

if ($missing -eq 0) {
    Write-Host "SUCCESS: All connections have distances."
}
else {
    Write-Host "WARNING: Some connections have no route."
}