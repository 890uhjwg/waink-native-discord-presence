# Writes a release's notes: how to install it, what changed since the release before (from the
# commits), and how it was built. The release workflow runs it for each v* tag; it runs the same
# on any clone with its tags:
#   pwsh tools/release_notes.ps1 -Tag v0.3.1 -Repository 890uhjwg/waink-native-discord-presence
param(
    [Parameter(Mandatory)] [string] $Tag,
    [Parameter(Mandatory)] [string] $Repository,
    [string] $BuildInfo = 'dist/BUILD-INFO.txt',
    [string] $Out = 'release-notes.md',
    [string] $Server = 'https://github.com'
)
$ErrorActionPreference = 'Stop'
$site = "$Server/$Repository"

# The release before: the nearest v* tag behind this one. None for the first release.
$previous = git describe --tags --abbrev=0 --match 'v*' "$Tag^" 2>$null
if ($LASTEXITCODE -ne 0) { $previous = $null }
$global:LASTEXITCODE = 0
$range = if ($previous) { "$previous..$Tag" } else { $Tag }

# One line per commit, newest first; merges are left out, they only join the others. The version a
# release commit names at the end of its subject (", v0.3.1") is the release's, so it goes.
$changes = git log --no-merges --format='%h%x09%H%x09%s' $range | ForEach-Object {
    $short, $full, $subject = $_ -split "`t", 3
    $plain = ($subject -replace '[;,]?\s*v\d+\.\d+\.\d+$', '').Trim()
    if (-not $plain) { $plain = $subject }
    "- $plain ([$short]($site/commit/$full))"
}
if ($LASTEXITCODE -ne 0) { throw "git log $range failed" }

$notes = @(
    '## Install'
    ''
    '1. Download **waink-native-discord-presence.dll** below.'
    "2. Drop it into your runner's ``mods`` folder ([which folder for each runner]($site#install))."
    '3. Start the Discord desktop app, then the game. Press **Insert** in the game for the settings menu.'
    ''
    'To update, replace the DLL: your settings stay. **waink-native-discord-presence.ini** is optional: put it beside the DLL to change settings by hand, each one explained in it; without it the defaults are used, and the in-game menu saves its changes there.'
    ''
    $(if ($previous) { "## Changes since $previous" } else { '## Changes' })
    ''
    $changes
    ''
    $(if ($previous) { "[Every change, file by file]($site/compare/$previous...$Tag)" })
)
if (Test-Path $BuildInfo) {
    $notes += @(
        ''
        '## Build'
        ''
        "Built by GitHub Actions from the tagged commit, nobody's upload; ``SHA256SUMS`` has each file's checksum and ``gh attestation verify waink-native-discord-presence.dll --repo $Repository`` checks where the DLL was built ([more]($site#builds-you-can-check))."
        ''
        '```text'
        (Get-Content $BuildInfo)
        '```'
    )
}
$notes | Set-Content $Out -Encoding utf8NoBOM
Get-Content $Out
