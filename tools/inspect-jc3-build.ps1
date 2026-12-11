[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [string]$GameExe
)

$ErrorActionPreference = 'Stop'

function Get-SteamRoots {
    $roots = @()
    $registryKeys = @(
        @{ Path = 'HKCU:\Software\Valve\Steam'; Name = 'SteamPath' },
        @{ Path = 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam'; Name = 'InstallPath' },
        @{ Path = 'HKLM:\SOFTWARE\Valve\Steam'; Name = 'InstallPath' }
    )

    foreach ($entry in $registryKeys) {
        try {
            $value = (Get-ItemProperty -LiteralPath $entry.Path -Name $entry.Name).($entry.Name)
            if ($value) { $roots += ($value -replace '/', '\').TrimEnd('\') }
        } catch { }
    }

    return @($roots | Sort-Object -Unique)
}

function Find-JustCause3Exe {
    $libraries = @()
    foreach ($root in (Get-SteamRoots)) {
        $libraries += $root
        $vdfPath = Join-Path $root 'steamapps\libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdfPath) {
            $text = Get-Content -LiteralPath $vdfPath -Raw
            foreach ($match in [regex]::Matches($text, '"path"\s*"((?:[^"\\]|\\.)*)"')) {
                $libraries += ($match.Groups[1].Value -replace '\\', '\')
            }
        }
    }

    foreach ($library in ($libraries | Sort-Object -Unique)) {
        $manifest = Join-Path $library 'steamapps\appmanifest_225540.acf'
        if (-not (Test-Path -LiteralPath $manifest)) { continue }
        $text = Get-Content -LiteralPath $manifest -Raw
        $dirMatch = [regex]::Match($text, '"installdir"\s*"([^"]+)"')
        if (-not $dirMatch.Success) { continue }
        $candidate = Join-Path $library (Join-Path 'steamapps\common' (Join-Path $dirMatch.Groups[1].Value 'JustCause3.exe'))
        if (Test-Path -LiteralPath $candidate) { return (Resolve-Path -LiteralPath $candidate).Path }
    }

    throw 'Could not find JustCause3.exe in Steam libraries. Pass the path explicitly: .\inspect-jc3-build.ps1 "D:\SteamLibrary\steamapps\common\Just Cause 3\JustCause3.exe"'
}

if (-not $GameExe) { $GameExe = Find-JustCause3Exe }
if (Test-Path -LiteralPath $GameExe -PathType Container) { $GameExe = Join-Path $GameExe 'JustCause3.exe' }
if (-not (Test-Path -LiteralPath $GameExe -PathType Leaf)) { throw "Executable not found: $GameExe" }
$GameExe = (Resolve-Path -LiteralPath $GameExe).Path

# The co-op mod needs to pin signatures/hooks to the exact executable. This CRC32 helper is for local diagnostics;
# it reads the file only and does not modify or upload anything.
$crcSource = @'
using System;
using System.IO;
public static class JC3Crc32 {
    private static readonly uint[] Table = BuildTable();
    private static uint[] BuildTable() {
        var table = new uint[256];
        for (uint i = 0; i < table.Length; i++) {
            uint c = i;
            for (int bit = 0; bit < 8; bit++) c = (c >> 1) ^ ((c & 1) == 1 ? 0xEDB88320u : 0u);
            table[i] = c;
        }
        return table;
    }
    public static uint Calculate(string path) {
        uint crc = 0xFFFFFFFFu;
        byte[] buffer = new byte[1024 * 1024];
        using (var stream = File.OpenRead(path)) {
            int read;
            while ((read = stream.Read(buffer, 0, buffer.Length)) > 0) {
                for (int i = 0; i < read; i++) crc = Table[(crc ^ buffer[i]) & 0xFF] ^ (crc >> 8);
            }
        }
        return ~crc;
    }
}
'@
Add-Type -TypeDefinition $crcSource -ErrorAction SilentlyContinue

$file = Get-Item -LiteralPath $GameExe
$version = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($GameExe)
$sha = (Get-FileHash -LiteralPath $GameExe -Algorithm SHA256).Hash
$crc = [JC3Crc32]::Calculate($GameExe).ToString('X8')

[pscustomobject]@{
    GameExe       = $GameExe
    FileVersion   = $version.FileVersion
    ProductVersion= $version.ProductVersion
    FileSizeBytes = $file.Length
    LastWriteUtc  = $file.LastWriteTimeUtc.ToString('o')
    CRC32         = $crc
    SHA256        = $sha
    Note          = 'Local diagnostics only. No game files changed and no data uploaded.'
} | ConvertTo-Json -Depth 3
