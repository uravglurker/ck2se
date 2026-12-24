# In-project command-line tool for this CK2SE native plugin project.
# Machine paths live outside the project in %LOCALAPPDATA%\CK2SE\<pluginid>.build.json
# (override the file with CK2SE_BUILD_CONFIG or --config <path>).
# Verbs: build, deploy, configure (reconfigure), show, help.

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$PluginId = 'modid'
$PluginName = 'Foo'
$ProjectDir = $PSScriptRoot

function Fail([string]$message) {
    [Console]::Error.WriteLine("[plugin] ERROR: $message")
    exit 1
}

function Write-Info([string]$message) {
    Write-Host "[plugin] $message"
}

function Resolve-FullPath([string]$raw, [string]$label) {
    if ([string]::IsNullOrWhiteSpace($raw)) {
        return ''
    }

    $value = $raw.Trim().Trim('"')
    $value = [Environment]::ExpandEnvironmentVariables($value)
    if ($value.StartsWith('~')) {
        $userHome = [Environment]::GetFolderPath('UserProfile')
        if ($value.Length -eq 1) {
            $value = $userHome
        } elseif ($value.StartsWith('~/') -or $value.StartsWith('~\')) {
            $value = Join-Path $userHome $value.Substring(2)
        }
    }

    if (-not [System.IO.Path]::IsPathRooted($value)) {
        $value = Join-Path (Get-Location).Path $value
    }

    try {
        $full = [System.IO.Path]::GetFullPath($value)
    } catch {
        Fail "$label is not a valid path: '$raw'."
    }

    if ($full.Length -gt 3 -and $full.EndsWith('\')) {
        $full = $full.TrimEnd('\')
    }

    return $full
}

function Get-ConfigPath([string]$override) {
    if (-not [string]::IsNullOrWhiteSpace($override)) {
        return Resolve-FullPath $override '--config'
    }

    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_BUILD_CONFIG)) {
        return Resolve-FullPath $env:CK2SE_BUILD_CONFIG 'CK2SE_BUILD_CONFIG'
    }

    $local = [Environment]::GetFolderPath('LocalApplicationData')
    if ([string]::IsNullOrWhiteSpace($local)) {
        Fail 'cannot resolve %LOCALAPPDATA% for the plugin build config; set CK2SE_BUILD_CONFIG to a file path or pass --config <path>.'
    }

    return (Join-Path (Join-Path $local 'CK2SE') ($PluginId + '.build.json'))
}

function Read-BuildConfig([string]$path, [switch]$AllowInvalid) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        return $null
    }

    try {
        $text = [System.IO.File]::ReadAllText($path)
        $obj = $text | ConvertFrom-Json
    } catch {
        if ($AllowInvalid) {
            return $null
        }

        Fail "cannot read build config '$path': $($_.Exception.Message). Fix the file or run '.\plugin.cmd configure'."
    }

    if ($null -eq $obj -or $obj -isnot [System.Management.Automation.PSCustomObject]) {
        if ($AllowInvalid) {
            return $null
        }

        Fail "build config '$path' must hold a JSON object; fix the file or run '.\plugin.cmd configure'."
    }

    $config = @{ ck2seDir = ''; includeDir = ''; modsRoot = ''; vsRoot = '' }
    foreach ($key in @('ck2seDir', 'includeDir', 'modsRoot', 'vsRoot')) {
        $prop = $obj.PSObject.Properties[$key]
        if ($null -eq $prop -or $null -eq $prop.Value) {
            continue
        }

        if ($prop.Value -isnot [string]) {
            if ($AllowInvalid) {
                return $null
            }

            Fail "build config '$path': key '$key' must be a string path; fix the file or run '.\plugin.cmd configure'."
        }

        $config[$key] = $prop.Value
    }

    return $config
}

function ConvertTo-JsonString([string]$value) {
    $builder = New-Object System.Text.StringBuilder
    [void]$builder.Append('"')
    foreach ($character in $value.ToCharArray()) {
        $code = [int]$character
        if ($character -eq '"') {
            [void]$builder.Append('\"')
        } elseif ($character -eq '\') {
            [void]$builder.Append('\\')
        } elseif ($character -eq "`n") {
            [void]$builder.Append('\n')
        } elseif ($character -eq "`r") {
            [void]$builder.Append('\r')
        } elseif ($character -eq "`t") {
            [void]$builder.Append('\t')
        } elseif ($code -lt 0x20) {
            [void]$builder.Append(('\u{0:x4}' -f $code))
        } else {
            [void]$builder.Append($character)
        }
    }

    [void]$builder.Append('"')
    return $builder.ToString()
}

function Save-BuildConfig([string]$path, [hashtable]$config) {
    $entries = New-Object System.Collections.ArrayList
    [void]$entries.Add('  "version": 1')
    [void]$entries.Add('  "pluginId": ' + (ConvertTo-JsonString $PluginId))
    foreach ($key in @('ck2seDir', 'includeDir', 'modsRoot', 'vsRoot')) {
        if (-not [string]::IsNullOrWhiteSpace($config[$key])) {
            [void]$entries.Add('  "' + $key + '": ' + (ConvertTo-JsonString $config[$key]))
        }
    }

    $json = "{`n" + ($entries -join ",`n") + "`n}`n"
    $directory = Split-Path -Parent $path
    try {
        if (-not [string]::IsNullOrWhiteSpace($directory) -and -not (Test-Path -LiteralPath $directory)) {
            [void](New-Item -ItemType Directory -Path $directory -Force)
        }

        $temp = $path + '.tmp'
        [System.IO.File]::WriteAllText($temp, $json, (New-Object System.Text.UTF8Encoding($false)))
        Move-Item -LiteralPath $temp -Destination $path -Force
    } catch {
        Fail "cannot write build config '$path': $($_.Exception.Message)"
    }
}

function Read-Ck2seUserConfig {
    $result = @{}
    $path = $env:CK2SE_CONFIG
    if ([string]::IsNullOrWhiteSpace($path)) {
        $local = [Environment]::GetFolderPath('LocalApplicationData')
        if ([string]::IsNullOrWhiteSpace($local)) {
            return $result
        }

        $path = Join-Path (Join-Path $local 'CK2SE') 'config.json'
    } else {
        $path = Resolve-FullPath $path 'CK2SE_CONFIG'
    }

    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        return $result
    }

    try {
        $obj = [System.IO.File]::ReadAllText($path) | ConvertFrom-Json
    } catch {
        return $result
    }

    if ($null -eq $obj -or $obj -isnot [System.Management.Automation.PSCustomObject]) {
        return $result
    }

    foreach ($key in @('installDir', 'modsRoot', 'vsRoot')) {
        $prop = $obj.PSObject.Properties[$key]
        if ($null -ne $prop -and $prop.Value -is [string] -and -not [string]::IsNullOrWhiteSpace($prop.Value)) {
            $result[$key] = $prop.Value
        }
    }

    return $result
}

function Test-IncludeDir([string]$dir) {
    if ([string]::IsNullOrWhiteSpace($dir)) {
        return $false
    }

    return ((Test-Path -LiteralPath (Join-Path $dir 'ck2se_plugin_api.h') -PathType Leaf) -and
        (Test-Path -LiteralPath (Join-Path $dir 'ck2se_hook.h') -PathType Leaf))
}

function Resolve-IncludeFromCk2seDir([string]$ck2seDir) {
    if ([string]::IsNullOrWhiteSpace($ck2seDir)) {
        return ''
    }

    foreach ($relative in @('ck2se\include', 'include')) {
        $candidate = Join-Path $ck2seDir $relative
        if (Test-IncludeDir $candidate) {
            return (Resolve-FullPath $candidate 'includeDir')
        }
    }

    return ''
}

function Find-Ck2seCheckoutAbove {
    $dir = $ProjectDir
    while (-not [string]::IsNullOrWhiteSpace($dir)) {
        if ((Test-Path -LiteralPath (Join-Path $dir 'ck2se.cmd') -PathType Leaf) -and
            (-not [string]::IsNullOrWhiteSpace((Resolve-IncludeFromCk2seDir $dir)))) {
            return $dir
        }

        $parent = Split-Path -Parent $dir
        if ([string]::IsNullOrWhiteSpace($parent) -or $parent -eq $dir) {
            return ''
        }

        $dir = $parent
    }

    return ''
}

function Find-Ck2seDir([hashtable]$existing, [hashtable]$userConfig) {
    $candidates = New-Object System.Collections.ArrayList
    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_INSTALL_DIR)) {
        [void]$candidates.Add((Resolve-FullPath $env:CK2SE_INSTALL_DIR 'CK2SE_INSTALL_DIR'))
    }

    if ($null -ne $existing -and -not [string]::IsNullOrWhiteSpace($existing['ck2seDir'])) {
        [void]$candidates.Add($existing['ck2seDir'])
    }

    $checkout = Find-Ck2seCheckoutAbove
    if (-not [string]::IsNullOrWhiteSpace($checkout)) {
        [void]$candidates.Add($checkout)
    }

    if ($userConfig.ContainsKey('installDir')) {
        [void]$candidates.Add($userConfig['installDir'])
    }

    $documents = [Environment]::GetFolderPath('MyDocuments')
    if (-not [string]::IsNullOrWhiteSpace($documents)) {
        [void]$candidates.Add((Join-Path $documents 'Paradox Interactive\Crusader Kings II\ck2se'))
    }

    foreach ($candidate in $candidates) {
        if ([string]::IsNullOrWhiteSpace($candidate) -or -not (Test-Path -LiteralPath $candidate -PathType Container)) {
            continue
        }

        if (-not [string]::IsNullOrWhiteSpace((Resolve-IncludeFromCk2seDir $candidate))) {
            return (Resolve-FullPath $candidate 'CK2SE folder')
        }
    }

    return ''
}

function Test-VsInstall([string]$dir) {
    if ([string]::IsNullOrWhiteSpace($dir)) {
        return $false
    }

    return ((Test-Path -LiteralPath (Join-Path $dir 'VC\Tools\MSVC') -PathType Container) -and
        (Test-Path -LiteralPath (Join-Path $dir 'VC\Auxiliary\Build\vcvars64.bat') -PathType Leaf))
}

function Find-VsInstall([string]$flag, [hashtable]$existing, [hashtable]$userConfig) {
    if (-not [string]::IsNullOrWhiteSpace($flag)) {
        $resolved = Resolve-FullPath $flag '--vs-root'
        if (-not (Test-VsInstall $resolved)) {
            Fail "Visual Studio install folder '$resolved' has no MSVC x64 C++ toolset (expected VC\Tools\MSVC and VC\Auxiliary\Build\vcvars64.bat)."
        }

        return $resolved
    }

    $candidates = New-Object System.Collections.ArrayList
    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_VS_ROOT)) {
        [void]$candidates.Add((Resolve-FullPath $env:CK2SE_VS_ROOT 'CK2SE_VS_ROOT'))
    }

    if ($null -ne $existing -and -not [string]::IsNullOrWhiteSpace($existing['vsRoot'])) {
        [void]$candidates.Add($existing['vsRoot'])
    }

    if ($userConfig.ContainsKey('vsRoot')) {
        [void]$candidates.Add($userConfig['vsRoot'])
    }

    foreach ($candidate in $candidates) {
        if ((-not [string]::IsNullOrWhiteSpace($candidate)) -and (Test-VsInstall $candidate)) {
            return (Resolve-FullPath $candidate 'vsRoot')
        }
    }

    $programFilesX86 = [Environment]::GetEnvironmentVariable('ProgramFiles(x86)')
    if (-not [string]::IsNullOrWhiteSpace($programFilesX86)) {
        $vswhere = Join-Path $programFilesX86 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (Test-Path -LiteralPath $vswhere -PathType Leaf) {
            $lines = @(& $vswhere -latest -products '*' -requires 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' -property installationPath 2>$null)
            foreach ($line in $lines) {
                $candidate = $line.Trim()
                if ($candidate.Length -gt 0 -and (Test-VsInstall $candidate)) {
                    return (Resolve-FullPath $candidate 'vsRoot')
                }
            }
        }
    }

    return ''
}

function Resolve-ModsRoot([string]$flag, [hashtable]$existing, [hashtable]$userConfig) {
    if (-not [string]::IsNullOrWhiteSpace($flag)) {
        return Resolve-FullPath $flag '--mods-root'
    }

    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_MODS_ROOT)) {
        return Resolve-FullPath $env:CK2SE_MODS_ROOT 'CK2SE_MODS_ROOT'
    }

    if ($null -ne $existing -and -not [string]::IsNullOrWhiteSpace($existing['modsRoot'])) {
        return (Resolve-FullPath $existing['modsRoot'] 'modsRoot')
    }

    if ($userConfig.ContainsKey('modsRoot')) {
        return (Resolve-FullPath $userConfig['modsRoot'] 'modsRoot/config')
    }

    $documents = [Environment]::GetFolderPath('MyDocuments')
    if (-not [string]::IsNullOrWhiteSpace($documents)) {
        return (Resolve-FullPath (Join-Path $documents 'Paradox Interactive\Crusader Kings II\mod') 'ModsRoot')
    }

    return ''
}

function Resolve-BuildIncludeDir([hashtable]$config) {
    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_INCLUDE_DIR)) {
        $dir = Resolve-FullPath $env:CK2SE_INCLUDE_DIR 'CK2SE_INCLUDE_DIR'
        if (Test-IncludeDir $dir) {
            return $dir
        }
    }

    if ($null -ne $config -and -not [string]::IsNullOrWhiteSpace($config['includeDir'])) {
        $dir = Resolve-FullPath $config['includeDir'] 'includeDir'
        if (Test-IncludeDir $dir) {
            return $dir
        }
    }

    if ($null -ne $config -and -not [string]::IsNullOrWhiteSpace($config['ck2seDir'])) {
        $dir = Resolve-IncludeFromCk2seDir (Resolve-FullPath $config['ck2seDir'] 'ck2seDir')
        if (-not [string]::IsNullOrWhiteSpace($dir)) {
            return $dir
        }
    }

    return ''
}

function Resolve-BuildModsRoot([hashtable]$config) {
    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_MODS_ROOT)) {
        return (Resolve-FullPath $env:CK2SE_MODS_ROOT 'CK2SE_MODS_ROOT')
    }

    if ($null -ne $config -and -not [string]::IsNullOrWhiteSpace($config['modsRoot'])) {
        return (Resolve-FullPath $config['modsRoot'] 'modsRoot')
    }

    if (-not [string]::IsNullOrWhiteSpace($env:USERPROFILE)) {
        return (Resolve-FullPath (Join-Path $env:USERPROFILE 'Documents\Paradox Interactive\Crusader Kings II\mod') 'ModsRoot')
    }

    return ''
}

function Ask-OrUse([string]$label, [string]$value, [string]$defaultValue, [bool]$yes) {
    if (-not [string]::IsNullOrWhiteSpace($value)) {
        return $value
    }

    if ($yes) {
        return $defaultValue
    }

    if ([Console]::IsInputRedirected) {
        Fail 'standard input is redirected; pass --yes to accept the discovered defaults or set the values with flags (--ck2se, --include-dir, --vs-root, --mods-root).'
    }

    if (-not [string]::IsNullOrWhiteSpace($defaultValue)) {
        $answer = Read-Host "$label [$defaultValue]"
        if ([string]::IsNullOrWhiteSpace($answer)) {
            return $defaultValue
        }

        return $answer.Trim().Trim('"')
    }

    $answer = Read-Host $label
    if ([string]::IsNullOrWhiteSpace($answer)) {
        Fail "$label is required."
    }

    return $answer.Trim().Trim('"')
}

function Parse-Arguments([string[]]$words, [string[]]$valueOptions, [string[]]$switchOptions, [string]$verb) {
    $values = @{}
    $switches = @{}
    $i = 0
    while ($i -lt $words.Count) {
        $word = $words[$i]
        if ($switchOptions -contains $word) {
            $switches[$word] = $true
            $i += 1
            continue
        }

        $matched = $false
        foreach ($option in $valueOptions) {
            if ($word -eq $option) {
                if ($i + 1 -ge $words.Count) {
                    Fail "$option needs a value."
                }

                $values[$option] = $words[$i + 1]
                $i += 2
                $matched = $true
                break
            }

            if ($word.StartsWith($option + '=', [System.StringComparison]::OrdinalIgnoreCase)) {
                $values[$option] = $word.Substring($option.Length + 1)
                $i += 1
                $matched = $true
                break
            }
        }

        if ($matched) {
            continue
        }

        if ($word.StartsWith('-')) {
            Fail "unknown option '$word' for '$verb'. Run '.\plugin.cmd help'."
        }

        Fail "unexpected argument '$word' for '$verb'."
    }

    return @{ values = $values; switches = $switches }
}

function Get-Option([hashtable]$parsed, [string]$name) {
    if ($parsed['values'].ContainsKey($name)) {
        return $parsed['values'][$name]
    }

    return ''
}

function Show-Usage {
    Write-Host @"
usage: plugin.cmd <verb> [options]

Verbs:
  build                 compile build\$PluginName.dll against the configured plugin headers
  deploy                build and copy the plugin into the resolved CK2 mod folder
  configure             discover or prompt for the machine paths and write
                        %LOCALAPPDATA%\CK2SE\$PluginId.build.json (alias: reconfigure)
  show                  print the config file path and its values
  help                  print this text

Options:
  --config <path>       use another build config file (default: CK2SE_BUILD_CONFIG,
                        else %LOCALAPPDATA%\CK2SE\$PluginId.build.json)
  --ck2se <dir>         configure: CK2SE checkout or install folder; the headers are
                        found under ck2se\include (checkout) or include (install)
                        (--ck2se > CK2SE_INSTALL_DIR > saved ck2seDir > checkout
                        above this project > user config installDir > Documents ck2se)
  --include-dir <dir>   configure: folder holding ck2se_plugin_api.h and ck2se_hook.h
                        (--include-dir > saved includeDir when no CK2SE folder is
                        resolved > headers derived from --ck2se or the prompted
                        CK2SE folder; build/deploy also honour CK2SE_INCLUDE_DIR)
  --mods-root <dir>     configure: CK2 mod folder (--mods-root > CK2SE_MODS_ROOT
                        > saved modsRoot > user config modsRoot > Documents\
                        Paradox Interactive\Crusader Kings II\mod)
  --vs-root <dir>       configure: Visual Studio 2022 install folder (--vs-root >
                        CK2SE_VS_ROOT > saved vsRoot > user config vsRoot > vswhere)
  --yes                 configure: accept the discovered defaults without prompting

A fresh clone on another machine needs no config file: run 'plugin.cmd configure'
(interactive or with flags/--yes), then 'plugin.cmd build' or 'plugin.cmd deploy'.
build and deploy resolve the same paths the config holds: include dir =
CK2SE_INCLUDE_DIR > config includeDir > headers from config ck2seDir; VS folder =
CK2SE_VS_ROOT > config vsRoot > vswhere; ModsRoot = CK2SE_MODS_ROOT > config modsRoot;
build config = --config > CK2SE_BUILD_CONFIG > %LOCALAPPDATA% default.
"@
}

function Import-VsEnvironment([string]$vcvars) {
    $cmd = $env:ComSpec
    if ([string]::IsNullOrWhiteSpace($cmd)) {
        $cmd = Join-Path $env:SystemRoot 'System32\cmd.exe'
    }

    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $cmd
    $psi.Arguments = '/d /s /c "call "' + $vcvars + '" >nul && set"'
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.CreateNoWindow = $true
    $process = [System.Diagnostics.Process]::Start($psi)
    $text = $process.StandardOutput.ReadToEnd()
    $errors = $process.StandardError.ReadToEnd()
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) {
        Fail "could not initialize the MSVC x64 environment from '$vcvars': $($errors.Trim())"
    }

    $count = 0
    foreach ($line in ($text -split "`r?`n")) {
        $equals = $line.IndexOf('=')
        if ($equals -le 0) {
            continue
        }

        $name = $line.Substring(0, $equals)
        if ($name.StartsWith('=')) {
            continue
        }

        $value = $line.Substring($equals + 1)
        try {
            [Environment]::SetEnvironmentVariable($name, $value)
        } catch {
            continue
        }

        $count += 1
    }

    if ($count -eq 0) {
        Fail "could not read the MSVC x64 environment from '$vcvars'."
    }
}

function Find-ClExe([string]$vsRoot) {
    $msvc = Join-Path $vsRoot 'VC\Tools\MSVC'
    $versions = @(Get-ChildItem -LiteralPath $msvc -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending)
    foreach ($version in $versions) {
        $candidate = Join-Path $version.FullName 'bin\Hostx64\x64\cl.exe'
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return $candidate
        }
    }

    Fail "cl.exe was not found under '$msvc' (expected VC\Tools\MSVC\<version>\bin\Hostx64\x64\cl.exe); install the Visual Studio 2022 'Desktop development with C++' workload or run '.\plugin.cmd configure'."
}

function Invoke-Compile([string]$includeDir, [string]$vsRoot) {
    $vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path -LiteralPath $vcvars -PathType Leaf)) {
        Fail "vcvars64.bat was not found in '$vsRoot'; pass the Visual Studio 2022 install folder to '.\plugin.cmd configure --vs-root'."
    }

    $buildDir = Join-Path $ProjectDir 'build'
    if (-not (Test-Path -LiteralPath $buildDir -PathType Container)) {
        [void](New-Item -ItemType Directory -Path $buildDir -Force)
    }

    $buildPrefix = $buildDir.TrimEnd('\') + '\'
    $sources = @(Get-ChildItem -LiteralPath $ProjectDir -Filter '*.cpp' -File -Recurse | Where-Object {
        $_.FullName.IndexOf($buildPrefix, [System.StringComparison]::OrdinalIgnoreCase) -ne 0
    } | Sort-Object FullName)
    if ($sources.Count -eq 0) {
        Fail "no .cpp source files found in '$ProjectDir'."
    }

    $cl = Find-ClExe $vsRoot
    Import-VsEnvironment $vcvars

    $parts = New-Object System.Collections.ArrayList
    foreach ($flag in @('/nologo', '/LD', '/std:c++20', '/MT', '/EHsc', '/W4', '/O2', '/DUNICODE', '/D_UNICODE', '/DWIN32_LEAN_AND_MEAN', '/DNOMINMAX')) {
        [void]$parts.Add($flag)
    }

    [void]$parts.Add('/I"' + $includeDir + '"')
    foreach ($source in $sources) {
        [void]$parts.Add('"' + $source.FullName + '"')
    }

    [void]$parts.Add('/Fe"' + $PluginName + '.dll"')
    $arguments = $parts -join ' '

    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $cl
    $psi.Arguments = $arguments
    $psi.WorkingDirectory = $buildDir
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.CreateNoWindow = $true
    $process = [System.Diagnostics.Process]::Start($psi)
    $errorTask = $process.StandardError.ReadToEndAsync()
    $stdout = $process.StandardOutput.ReadToEnd()
    $process.WaitForExit()
    $stderr = $errorTask.Result
    if (-not [string]::IsNullOrWhiteSpace($stdout)) {
        Write-Host $stdout.TrimEnd()
    }

    if (-not [string]::IsNullOrWhiteSpace($stderr)) {
        [Console]::Error.WriteLine($stderr.TrimEnd())
    }

    if ($process.ExitCode -ne 0) {
        Fail "cl.exe failed with exit code $($process.ExitCode)."
    }

    $dll = Join-Path $buildDir ($PluginName + '.dll')
    if (-not (Test-Path -LiteralPath $dll -PathType Leaf)) {
        Fail "the compiler finished but '$dll' is missing."
    }

    return $dll
}

function Invoke-Build([string]$verb, [bool]$deploy, [hashtable]$parsed) {
    $configPath = Get-ConfigPath (Get-Option $parsed '--config')
    $config = Read-BuildConfig $configPath

    $includeDir = Resolve-BuildIncludeDir $config
    if ([string]::IsNullOrWhiteSpace($includeDir)) {
        Fail "ck2se_plugin_api.h was not found. Run '.\plugin.cmd configure' in this project, set CK2SE_INCLUDE_DIR to the plugin header folder, or pass --ck2se <CK2SE checkout or install> to configure."
    }

    $vsRoot = Find-VsInstall '' $config (Read-Ck2seUserConfig)
    if ([string]::IsNullOrWhiteSpace($vsRoot)) {
        Fail "Visual Studio 2022 with the MSVC x64 C++ toolset was not found. Run '.\plugin.cmd configure' in this project or pass --vs-root <install dir> to configure."
    }

    $modsRoot = Resolve-BuildModsRoot $config
    if ($deploy -and [string]::IsNullOrWhiteSpace($modsRoot)) {
        Fail "could not resolve a CK2 mod folder. Run '.\plugin.cmd configure' or set CK2SE_MODS_ROOT."
    }

    $dll = Invoke-Compile $includeDir $vsRoot
    Write-Info "built build\$PluginName.dll"

    if ($deploy) {
        $modDir = Join-Path $modsRoot $PluginId
        if (Test-Path -LiteralPath $modDir) {
            Remove-Item -LiteralPath $modDir -Recurse -Force
        }

        $pluginsDir = Join-Path $modDir 'ck2se\plugins'
        [void](New-Item -ItemType Directory -Path $pluginsDir -Force)

        $launcher = Join-Path $modsRoot ($PluginId + '.mod')
        Copy-Item -LiteralPath (Join-Path $ProjectDir 'launcher.mod') -Destination $launcher -Force
        $descriptor = Join-Path $modDir 'descriptor.mod'
        Copy-Item -LiteralPath (Join-Path $ProjectDir 'descriptor.mod') -Destination $descriptor -Force
        $targetDll = Join-Path $pluginsDir ($PluginName + '.dll')
        Copy-Item -LiteralPath $dll -Destination $targetDll -Force
        Write-Info "deployed '$PluginId' into $modsRoot"
        Write-Info "  $launcher"
        Write-Info "  $descriptor"
        Write-Info "  $targetDll"

        $configJson = Join-Path $ProjectDir ($PluginName + '.json')
        if (Test-Path -LiteralPath $configJson -PathType Leaf) {
            $targetJson = Join-Path $pluginsDir ($PluginName + '.json')
            Copy-Item -LiteralPath $configJson -Destination $targetJson -Force
            Write-Info "  $targetJson"
        }
    }
}

function Invoke-Configure([hashtable]$parsed) {
    $yes = $parsed['switches'].ContainsKey('--yes') -or $parsed['switches'].ContainsKey('-y')
    $configPath = Get-ConfigPath (Get-Option $parsed '--config')
    $existing = Read-BuildConfig $configPath -AllowInvalid
    $userConfig = Read-Ck2seUserConfig

    $flagCk2se = Get-Option $parsed '--ck2se'
    $flagIncludeDir = Get-Option $parsed '--include-dir'
    $flagModsRoot = Get-Option $parsed '--mods-root'
    $flagVsRoot = Get-Option $parsed '--vs-root'

    $ck2seDir = ''
    $includeDir = ''
    if (-not [string]::IsNullOrWhiteSpace($flagIncludeDir)) {
        $includeDir = Resolve-FullPath $flagIncludeDir '--include-dir'
        if (-not (Test-IncludeDir $includeDir)) {
            Fail "ck2se_plugin_api.h and ck2se_hook.h were not found in '$includeDir' (--include-dir)."
        }

        if (-not [string]::IsNullOrWhiteSpace($flagCk2se)) {
            $ck2seDir = Resolve-FullPath $flagCk2se '--ck2se'
            if (-not (Test-Path -LiteralPath $ck2seDir -PathType Container)) {
                Fail "the CK2SE folder '$ck2seDir' does not exist (--ck2se)."
            }
        } elseif ($null -ne $existing -and -not [string]::IsNullOrWhiteSpace($existing['ck2seDir'])) {
            $ck2seDir = $existing['ck2seDir']
        }
    } elseif (-not [string]::IsNullOrWhiteSpace($flagCk2se)) {
        $ck2seDir = Resolve-FullPath $flagCk2se '--ck2se'
        if (-not (Test-Path -LiteralPath $ck2seDir -PathType Container)) {
            Fail "the CK2SE folder '$ck2seDir' does not exist (--ck2se)."
        }

        $includeDir = Resolve-IncludeFromCk2seDir $ck2seDir
        if ([string]::IsNullOrWhiteSpace($includeDir)) {
            Fail "ck2se_plugin_api.h and ck2se_hook.h were not found under '$ck2seDir' (looked in ck2se\include and include). Pass --include-dir <folder holding the headers>."
        }
    } else {
        $defaultCk2se = Find-Ck2seDir $existing $userConfig
        if ([string]::IsNullOrWhiteSpace($defaultCk2se) -and $null -ne $existing -and
            -not [string]::IsNullOrWhiteSpace($existing['includeDir']) -and (Test-IncludeDir $existing['includeDir'])) {
            $includeDir = Resolve-FullPath $existing['includeDir'] 'includeDir'
            $ck2seDir = $existing['ck2seDir']
        } else {
            $answer = Ask-OrUse 'CK2SE checkout or install folder' '' $defaultCk2se $yes
            if (-not [string]::IsNullOrWhiteSpace($answer)) {
                $ck2seDir = Resolve-FullPath $answer 'CK2SE folder'
                if (-not (Test-Path -LiteralPath $ck2seDir -PathType Container)) {
                    Fail "the CK2SE folder '$ck2seDir' does not exist."
                }

                $includeDir = Resolve-IncludeFromCk2seDir $ck2seDir
                if ([string]::IsNullOrWhiteSpace($includeDir)) {
                    Fail "ck2se_plugin_api.h and ck2se_hook.h were not found under '$ck2seDir' (looked in ck2se\include and include). Pass --include-dir <folder holding the headers> or --ck2se <CK2SE checkout or install folder>."
                }
            }
        }
    }

    if ([string]::IsNullOrWhiteSpace($includeDir)) {
        Fail "ck2se_plugin_api.h was not found. Pass --ck2se <CK2SE checkout or install folder> or --include-dir <folder holding ck2se_plugin_api.h and ck2se_hook.h>."
    }

    $vsRoot = Find-VsInstall $flagVsRoot $existing $userConfig
    if ([string]::IsNullOrWhiteSpace($vsRoot)) {
        $vsRoot = Ask-OrUse 'Visual Studio 2022 install folder' '' '' $yes
    }

    if ([string]::IsNullOrWhiteSpace($vsRoot)) {
        Fail "Visual Studio 2022 with the MSVC x64 C++ toolset was not found (vswhere found no install with the C++ toolset). Install the 'Desktop development with C++' workload or pass --vs-root <install dir>."
    }

    $vsRoot = Resolve-FullPath $vsRoot 'Visual Studio folder'
    if (-not (Test-VsInstall $vsRoot)) {
        Fail "Visual Studio install folder '$vsRoot' has no MSVC x64 C++ toolset (expected VC\Tools\MSVC and VC\Auxiliary\Build\vcvars64.bat)."
    }

    $modsRoot = Resolve-ModsRoot $flagModsRoot $existing $userConfig
    if ([string]::IsNullOrWhiteSpace($flagModsRoot)) {
        $modsRoot = Ask-OrUse 'CK2 mod folder' '' $modsRoot $yes
    }

    $modsRoot = Resolve-FullPath $modsRoot 'CK2 mod folder'
    if ([string]::IsNullOrWhiteSpace($modsRoot)) {
        Fail 'a CK2 mod folder is required; pass --mods-root <dir>.'
    }

    $config = @{
        ck2seDir = $ck2seDir
        includeDir = $includeDir
        modsRoot = $modsRoot
        vsRoot = $vsRoot
    }
    Save-BuildConfig $configPath $config

    Write-Info "config:     $configPath"
    Write-Info "ck2seDir:   $ck2seDir"
    Write-Info "includeDir: $includeDir"
    Write-Info "modsRoot:   $modsRoot"
    Write-Info "vsRoot:     $vsRoot"
    Write-Info 'wrote the plugin build config; run .\plugin.cmd build or .\plugin.cmd deploy'
}

function Invoke-Show([hashtable]$parsed) {
    $configPath = Get-ConfigPath (Get-Option $parsed '--config')
    $config = Read-BuildConfig $configPath
    Write-Info "project:    $ProjectDir"
    if ($null -eq $config) {
        Write-Info "config:     $configPath (missing; run .\plugin.cmd configure)"
        exit 0
    }

    Write-Info "config:     $configPath"
    Write-Info "ck2seDir:   $($config['ck2seDir'])"
    Write-Info "includeDir: $($config['includeDir'])"
    Write-Info "modsRoot:   $($config['modsRoot'])"
    Write-Info "vsRoot:     $($config['vsRoot'])"
}

if ($args.Count -eq 0) {
    Show-Usage
    exit 2
}

$verb = $args[0].ToLowerInvariant()
$rest = @()
if ($args.Count -gt 1) {
    $rest = @($args[1..($args.Count - 1)])
}

switch ($verb) {
    'help' {
        Show-Usage
        exit 0
    }
    '--help' {
        Show-Usage
        exit 0
    }
    '-h' {
        Show-Usage
        exit 0
    }
    'build' {
        $parsed = Parse-Arguments $rest @('--config') @() $verb
        Invoke-Build $verb $false $parsed
        exit 0
    }
    'deploy' {
        $parsed = Parse-Arguments $rest @('--config') @() $verb
        Invoke-Build $verb $true $parsed
        exit 0
    }
    'configure' {
        $parsed = Parse-Arguments $rest @('--ck2se', '--include-dir', '--mods-root', '--vs-root', '--config') @('--yes', '-y') $verb
        Invoke-Configure $parsed
        exit 0
    }
    'reconfigure' {
        $parsed = Parse-Arguments $rest @('--ck2se', '--include-dir', '--mods-root', '--vs-root', '--config') @('--yes', '-y') $verb
        Invoke-Configure $parsed
        exit 0
    }
    'show' {
        $parsed = Parse-Arguments $rest @('--config') @() $verb
        Invoke-Show $parsed
        exit 0
    }
    default {
        Fail "unknown verb '$verb'. Run '.\plugin.cmd help'."
    }
}
