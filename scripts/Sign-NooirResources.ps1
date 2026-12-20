[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Candidate,
    [Parameter(Mandatory)][string]$OwnerKey,
    [Parameter(Mandatory)][string]$Output,
    [string]$ReviewedInventory = (Join-Path $PSScriptRoot '..\resources\catalogs\review\final-unsigned\unsigned-resource-inventory.json'),
    [Parameter(Mandatory)][UInt64]$LanguageSequence,
    [Parameter(Mandatory)][UInt64]$HyphenationSequence,
    [Parameter(Mandatory)][UInt64]$BitmapFontSequence
)
$ErrorActionPreference = 'Stop'
Get-Command py, openssl -ErrorAction Stop | Out-Null
$Candidate = (Resolve-Path -LiteralPath $Candidate).Path
$OwnerKey = (Resolve-Path -LiteralPath $OwnerKey).Path
if (Test-Path -LiteralPath $Output) { throw 'Choose a new signing output directory.' }
if (!$LanguageSequence -or !$HyphenationSequence -or !$BitmapFontSequence) {
    throw 'Each category requires a positive approved sequence.'
}

$inventory = Get-Content -LiteralPath $ReviewedInventory -Encoding UTF8 -Raw |
    ConvertFrom-Json
$sequences = [ordered]@{
    language = $LanguageSequence
    hyphenation = $HyphenationSequence
    'bitmap-font' = $BitmapFontSequence
}
foreach ($kind in $sequences.Keys) {
    $entry = $inventory.firmwareCatalogs.$kind
    $catalog = Join-Path $Candidate $entry.path
    if ((Get-FileHash -LiteralPath $catalog -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.sha256) {
        throw "Catalog hash does not match the unsigned inventory: $kind"
    }
}

foreach ($kind in $sequences.Keys) {
    $base = Join-Path $Candidate "firmware-provisioning/$kind"
    & py -3 (Join-Path $PSScriptRoot 'prepare_signed_resource_catalog.py') `
        --catalog (Join-Path $base "$kind.json") --assets (Join-Path $base 'assets') `
        --signing-key $OwnerKey --sequence ($sequences[$kind].ToString()) --output (Join-Path $Output $kind)
    if ($LASTEXITCODE -ne 0) { throw "Signing or signature verification failed for $kind. Publish nothing from this output." }
}
Write-Output 'All three catalogs signed and verified locally.'
