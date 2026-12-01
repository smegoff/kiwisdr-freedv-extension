param(
  [Parameter(Mandatory)][string]$Api,
  [Parameter(Mandatory)][string]$Node,
  [Parameter(Mandatory)][int]$Vmid,
  [Parameter(Mandatory)][ValidateNotNullOrEmpty()][string[]]$KeepSnapshots,
  [string]$Username = 'root@pam',
  [switch]$Apply
)

$ErrorActionPreference = 'Stop'

. "$PSScriptRoot/pve-request.ps1"
$script:Cookie = $null
$script:Csrf = $null
$script:TokenHeader = $null

function Wait-PveTask([Parameter(Mandatory)][string]$Upid) {
  $task = [uri]::EscapeDataString($Upid)
  $deadline = (Get-Date).AddMinutes(2)
  do {
    $status = Invoke-PveRequest GET "nodes/$Node/tasks/$task/status"
    if ($status.status -eq 'stopped') {
      if ($status.exitstatus -ne 'OK') {
        throw "Snapshot deletion task failed: $($status.exitstatus)"
      }
      return
    }
    Start-Sleep -Seconds 1
  } while ((Get-Date) -lt $deadline)
  throw "Timed out waiting for snapshot deletion task $Upid"
}

$tokenId = $env:PVE_API_TOKEN_ID
$tokenSecret = $env:PVE_API_TOKEN_SECRET
if ($tokenId -or $tokenSecret) {
  if (-not ($tokenId -and $tokenSecret)) {
    throw 'Set both PVE_API_TOKEN_ID and PVE_API_TOKEN_SECRET'
  }
  $script:TokenHeader = "PVEAPIToken=$tokenId=$tokenSecret"
} else {
  if (-not $env:PVE_PASSWORD) {
    throw 'Set PVE_API_TOKEN_ID/PVE_API_TOKEN_SECRET or PVE_PASSWORD'
  }
  $auth = Invoke-PveRequest POST 'access/ticket' @{
    username = $Username
    password = $env:PVE_PASSWORD
  }
  $script:Cookie = $auth.ticket
  $script:Csrf = $auth.CSRFPreventionToken
}

$snapshots = @(Invoke-PveRequest GET "nodes/$Node/lxc/$Vmid/snapshot")
$names = @($snapshots | ForEach-Object name | Where-Object { $_ -and $_ -ne 'current' })
$missing = @($KeepSnapshots | Where-Object { $_ -notin $names })
if ($missing) { throw "Required keep snapshot is missing: $($missing -join ', ')" }

$remove = @($names | Where-Object { $_ -notin $KeepSnapshots } | Sort-Object)
"retained=$($KeepSnapshots -join ',')"
"remove_count=$($remove.Count)"
$remove | ForEach-Object { "remove=$_" }

if (-not $Apply) {
  'dry_run=true; rerun with -Apply after reviewing the list'
  exit 0
}

foreach ($name in $remove) {
  $encoded = [uri]::EscapeDataString($name)
  "deleting=$name"
  $upid = Invoke-PveRequest DELETE "nodes/$Node/lxc/$Vmid/snapshot/$encoded"
  Wait-PveTask $upid
}

$remaining = @(Invoke-PveRequest GET "nodes/$Node/lxc/$Vmid/snapshot" |
  ForEach-Object name | Where-Object { $_ -and $_ -ne 'current' } | Sort-Object)
if (@($remaining | Where-Object { $_ -notin $KeepSnapshots })) {
  throw "Unexpected snapshots remain: $($remaining -join ', ')"
}
"remaining=$($remaining -join ',')"
