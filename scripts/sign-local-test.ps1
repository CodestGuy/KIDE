#requires -Version 5.1
<#
.SYNOPSIS
    Signs local KIDE test executables with a machine-local self-signed
    certificate so Windows does not show the "Unknown publisher" prompt.

.DESCRIPTION
    LOCAL TESTING ONLY.

    This script creates a self-signed code-signing certificate in the current
    user's certificate store, trusts it for the current user, and signs the
    given executable. The private key never leaves the Windows certificate
    store and is never written into this repository or into a release package.

    The real release pipeline (installer/build-release.ps1 and publish.ps1)
    must NOT call this script. Public releases require a real code-signing
    certificate and a proper timestamp.

.PARAMETER Path
    Executables to sign. Defaults to the canonical local test app.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\scripts\sign-local-test.ps1

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\scripts\sign-local-test.ps1 `
        -Path .\release\KIDE-1.0.0\app\KIDE.exe
#>
[CmdletBinding()]
param(
    [string[]]$Path
)

$ErrorActionPreference = 'Stop'
$subject = 'CN=KIDE Local Test'
$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $Path -or $Path.Count -eq 0) {
    $Path = @(Join-Path $repoRoot 'release\KIDE-1.0.0\app\KIDE.exe')
}

function Get-LocalTestCertificate {
    $candidates = @(Get-ChildItem Cert:\CurrentUser\My |
        Where-Object {
            $_.Subject -eq $subject -and
            $_.HasPrivateKey -and
            $_.NotAfter -gt (Get-Date).AddDays(30)
        } |
        Sort-Object NotAfter -Descending)

    if ($candidates.Count -gt 0) {
        return $candidates[0]
    }

    Write-Host "Creating local code-signing certificate: $subject"
    return New-SelfSignedCertificate `
        -Type CodeSigningCert `
        -Subject $subject `
        -CertStoreLocation 'Cert:\CurrentUser\My' `
        -KeySpec Signature `
        -KeyExportPolicy Exportable `
        -KeyAlgorithm RSA `
        -KeyLength 3072 `
        -HashAlgorithm SHA256 `
        -NotAfter (Get-Date).AddYears(5)
}

function Trust-LocalTestCertificate {
    param([System.Security.Cryptography.X509Certificates.X509Certificate2]$Certificate)

    $cerPath = Join-Path ([System.IO.Path]::GetTempPath()) `
        ("KIDE-local-test-" + [Guid]::NewGuid().ToString('N') + '.cer')
    try {
        Export-Certificate -Cert $Certificate -FilePath $cerPath -Type CERT | Out-Null
        foreach ($storeName in @('Root', 'TrustedPublisher')) {
            $store = New-Object System.Security.Cryptography.X509Certificates.X509Store `
                -ArgumentList $storeName, ([System.Security.Cryptography.X509Certificates.StoreLocation]::CurrentUser)
            try {
                $store.Open([System.Security.Cryptography.X509Certificates.OpenFlags]::ReadOnly)
                $alreadyPresent = $store.Certificates |
                    Where-Object { $_.Thumbprint -eq $Certificate.Thumbprint }
            } finally {
                $store.Close()
            }
            if (-not $alreadyPresent) {
                Import-Certificate -FilePath $cerPath `
                    -CertStoreLocation ("Cert:\CurrentUser\" + $storeName) | Out-Null
                Write-Host "Trusted certificate in CurrentUser\$storeName"
            }
        }
    } finally {
        Remove-Item -LiteralPath $cerPath -Force -ErrorAction SilentlyContinue
    }
}

$certificate = Get-LocalTestCertificate
Trust-LocalTestCertificate -Certificate $certificate

$failed = @()
foreach ($item in $Path) {
    if (-not (Test-Path -LiteralPath $item -PathType Leaf)) {
        Write-Warning "Not found: $item"
        $failed += $item
        continue
    }

    $fullPath = (Resolve-Path -LiteralPath $item).Path
    try {
        $signature = Set-AuthenticodeSignature `
            -FilePath $fullPath `
            -Certificate $certificate `
            -HashAlgorithm SHA256
        if ($signature.Status -ne 'Valid') {
            throw "$($signature.Status): $($signature.StatusMessage)"
        }
        $signed = Get-AuthenticodeSignature -LiteralPath $fullPath
        Write-Host ("Signed: {0}" -f $fullPath)
        Write-Host ("  Publisher: {0}" -f $signed.SignerCertificate.Subject)
        Write-Host ("  Thumbprint: {0}" -f $signed.SignerCertificate.Thumbprint)
        Write-Host ("  Status: {0}" -f $signed.Status)
    } catch {
        Write-Warning ("Signing failed for {0}: {1}" -f $fullPath, $_.Exception.Message)
        $failed += $fullPath
    }
}

if ($failed.Count -gt 0) {
    exit 1
}
