param(
  [Parameter(Mandatory)][string]$Api,
  [Parameter(Mandatory)][string]$Node,
  [Parameter(Mandatory)][int]$Vmid,
  [Parameter(Mandatory)][string]$Storage,
  [Parameter(Mandatory)][string]$Template,
  [Parameter(Mandatory)][string]$Mac,
  [string]$Hostname = 'freedv-decoder',
  [string]$Bridge = 'vmbr0',
  [ValidateRange(1, 64)][int]$Cores = 2,
  [ValidateRange(512, 131072)][int]$MemoryMB = 2048,
  [ValidateRange(8, 1024)][int]$DiskGB = 16
)
$ErrorActionPreference = 'Stop'
if ($Mac -notmatch '^(?i:[0-9a-f]{2}:){5}[0-9a-f]{2}$') { throw 'Mac must be six hexadecimal octets' }

. "$PSScriptRoot/../tools/pve-request.ps1"
$script:Cookie = $null
$script:Csrf = $null
$script:TokenHeader = $null

if ($env:PVE_API_TOKEN_ID -and $env:PVE_API_TOKEN_SECRET) {
  $script:TokenHeader = "PVEAPIToken=$($env:PVE_API_TOKEN_ID)=$($env:PVE_API_TOKEN_SECRET)"
} elseif ($env:PVE_PASSWORD -and -not ($env:PVE_API_TOKEN_ID -or $env:PVE_API_TOKEN_SECRET)) {
  $auth = Invoke-PveRequest POST 'access/ticket' @{username='root@pam'; password=$env:PVE_PASSWORD}
  $script:Cookie = $auth.ticket
  $script:Csrf = $auth.CSRFPreventionToken
} else { throw 'Supply both Proxmox API token variables, or PVE_PASSWORD' }

$existing = Invoke-PveRequest GET 'cluster/resources?type=vm' | Where-Object vmid -eq $Vmid
if ($existing) { throw "VMID $Vmid already exists" }

$task = Invoke-PveRequest POST "nodes/$Node/lxc" @{
  vmid=$Vmid; hostname=$Hostname; ostemplate=$Template
  storage=$Storage; rootfs="${Storage}:${DiskGB}"; cores=$Cores; memory=$MemoryMB; swap=0
  unprivileged=1; onboot=1; start=0; net0="name=eth0,bridge=$Bridge,firewall=1,hwaddr=$Mac,ip=dhcp,type=veth"
  features='nesting=0'; tags='freedv;kiwisdr'
}
"creation_task=$task"
"Reserve MAC $Mac in DHCP before starting decoder LXC $Vmid."
