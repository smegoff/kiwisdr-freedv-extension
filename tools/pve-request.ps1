# Use the operating system trust store (import the verified cluster CA first).
# Secrets remain in the PowerShell process; do not forward them on redirects.
function Invoke-PveRequest([string]$Method, [string]$Path, [hashtable]$Fields = @{}) {
  $endpoint = [uri]$Api
  if (-not $endpoint.IsAbsoluteUri -or $endpoint.Scheme -ne 'https' -or
      $endpoint.UserInfo -or $endpoint.Query -or $endpoint.Fragment) {
    throw 'Use an HTTPS Proxmox API URL with a trusted certificate'
  }
  $uri = [uri]($Api.TrimEnd('/') + '/' + $Path)
  $session = New-Object Microsoft.PowerShell.Commands.WebRequestSession
  $headers = @{}
  if ($script:TokenHeader) { $headers.Authorization = $script:TokenHeader }
  if ($script:Cookie) {
    $session.Cookies.Add($uri, [System.Net.Cookie]::new('PVEAuthCookie', $script:Cookie))
  }
  if ($script:Csrf -and $Method -ne 'GET') { $headers.CSRFPreventionToken = $script:Csrf }
  $params = @{ Uri=$uri; Method=$Method; Headers=$headers; WebSession=$session;
    MaximumRedirection=0; TimeoutSec=30; ErrorAction='Stop'; Verbose=$false; Debug=$false }
  if ($Fields.Count) { $params.Body = $Fields }
  try { $result = Invoke-RestMethod @params } catch { throw "Proxmox request failed: $Method $Path (verify cluster CA, hostname and privileges)" }
  if ($result.errors) { throw "Proxmox rejected $Method $Path" }
  return $result.data
}
