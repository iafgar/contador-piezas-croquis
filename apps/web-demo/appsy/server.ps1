param(
  [string]$Root = (Join-Path $PSScriptRoot 'app'),
  [string]$Prefix = 'http://localhost:5173/'
)

$ErrorActionPreference = 'Stop'

$rootFull = [IO.Path]::GetFullPath($Root)
$mime = @{
  '.html' = 'text/html; charset=utf-8'
  '.htm'  = 'text/html; charset=utf-8'
  '.css'  = 'text/css; charset=utf-8'
  '.js'   = 'text/javascript; charset=utf-8'
  '.mjs'  = 'text/javascript; charset=utf-8'
  '.json' = 'application/json; charset=utf-8'
  '.png'  = 'image/png'
  '.jpg'  = 'image/jpeg'
  '.jpeg' = 'image/jpeg'
  '.gif'  = 'image/gif'
  '.webp' = 'image/webp'
  '.svg'  = 'image/svg+xml'
  '.ico'  = 'image/x-icon'
  '.webmanifest' = 'application/manifest+json'
  '.woff' = 'font/woff'
  '.woff2'= 'font/woff2'
  '.txt'  = 'text/plain; charset=utf-8'
}

$listener = New-Object System.Net.HttpListener
$listener.Prefixes.Add($Prefix)
$listener.Start()
Write-Host "Piezas MVP sirviendo $rootFull en $Prefix"
Write-Host "Cierra esta ventana o pulsa Ctrl+C para detener."

try {
  while ($listener.IsListening) {
    $ctx = $null
    try {
      $ctx = $listener.GetContext()
      $req = $ctx.Request
      $res = $ctx.Response

      $rel = [Uri]::UnescapeDataString($req.Url.AbsolutePath).TrimStart('/')
      if ([string]::IsNullOrWhiteSpace($rel)) { $rel = 'index.html' }
      $rel = $rel.Replace('/', [IO.Path]::DirectorySeparatorChar)
      $full = [IO.Path]::GetFullPath((Join-Path $rootFull $rel))

      if (-not $full.StartsWith($rootFull, [StringComparison]::OrdinalIgnoreCase)) {
        $res.StatusCode = 403
        $body = [Text.Encoding]::UTF8.GetBytes('403')
        $res.ContentLength64 = $body.Length
        if ($req.HttpMethod -ne 'HEAD') { $res.OutputStream.Write($body, 0, $body.Length) }
      }
      elseif (Test-Path -LiteralPath $full -PathType Container) {
        $full = Join-Path $full 'index.html'
        if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
          $res.StatusCode = 404
          $body = [Text.Encoding]::UTF8.GetBytes('404')
          $res.ContentLength64 = $body.Length
          if ($req.HttpMethod -ne 'HEAD') { $res.OutputStream.Write($body, 0, $body.Length) }
        }
        else {
          $bytes = [IO.File]::ReadAllBytes($full)
          $ext = [IO.Path]::GetExtension($full).ToLowerInvariant()
          $res.ContentType = if ($mime.ContainsKey($ext)) { $mime[$ext] } else { 'application/octet-stream' }
          $res.Headers['Cache-Control'] = 'no-store, no-cache, must-revalidate'
          $res.Headers['X-Content-Type-Options'] = 'nosniff'
          $res.ContentLength64 = $bytes.Length
          if ($req.HttpMethod -ne 'HEAD') { $res.OutputStream.Write($bytes, 0, $bytes.Length) }
        }
      }
      elseif (Test-Path -LiteralPath $full -PathType Leaf) {
        $bytes = [IO.File]::ReadAllBytes($full)
        $ext = [IO.Path]::GetExtension($full).ToLowerInvariant()
        $res.ContentType = if ($mime.ContainsKey($ext)) { $mime[$ext] } else { 'application/octet-stream' }
        $res.Headers['Cache-Control'] = 'no-store, no-cache, must-revalidate'
        $res.Headers['X-Content-Type-Options'] = 'nosniff'
        $res.ContentLength64 = $bytes.Length
        if ($req.HttpMethod -ne 'HEAD') { $res.OutputStream.Write($bytes, 0, $bytes.Length) }
      }
      else {
        $res.StatusCode = 404
        $body = [Text.Encoding]::UTF8.GetBytes("404 - $rel")
        $res.ContentType = 'text/plain; charset=utf-8'
        $res.ContentLength64 = $body.Length
        if ($req.HttpMethod -ne 'HEAD') { $res.OutputStream.Write($body, 0, $body.Length) }
      }
    }
    catch {
      # Client disconnected or malformed request: keep serving.
    }
    finally {
      if ($ctx -ne $null) {
        try { $ctx.Response.Close() } catch { }
      }
    }
  }
}
finally {
  try { $listener.Stop(); $listener.Close() } catch { }
}
