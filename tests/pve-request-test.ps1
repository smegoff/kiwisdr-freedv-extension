$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../tools/pve-request.ps1"
$script:called = 0
function Invoke-RestMethod {
  param($Uri,$Method,$Headers,$WebSession,$MaximumRedirection,$TimeoutSec,$ErrorAction,$Verbose,$Debug,$Body)
  $script:called++
  if ($Uri.Scheme -ne 'https' -or $MaximumRedirection -ne 0) { throw 'invalid transport' }
  if ($script:Cookie -and $WebSession.Cookies.GetCookies($Uri)['PVEAuthCookie'].Value -ne 'test-ticket') {
    throw 'missing ticket'
  }
  if ($Method -eq 'DELETE' -and $Headers.CSRFPreventionToken -ne 'test-csrf') { throw 'missing CSRF token' }
  if ($script:TokenHeader -and $Headers.Authorization -ne 'PVEAPIToken=test') { throw 'missing token' }
  return @{data='OK'}
}
$api = 'https://pve.example.test/api2/json'
$script:Cookie = 'test-ticket'
$script:Csrf = 'test-csrf'
if ((Invoke-PveRequest DELETE 'nodes/test') -ne 'OK') { throw 'ticket request failed' }
$script:Cookie = $null
$script:TokenHeader = 'PVEAPIToken=test'
if ((Invoke-PveRequest GET 'version') -ne 'OK') { throw 'token request failed' }
$api = 'http://pve.example.test/api2/json'
try { Invoke-PveRequest GET 'version' } catch {}
if ($called -ne 2) { throw 'untrusted URL reached request layer' }
'Proxmox request policy tests passed'
