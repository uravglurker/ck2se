# In-project command-line tool for this CK2NET mod project.
# Machine paths live outside the project in %LOCALAPPDATA%\CK2SE\<modid>.build.json
# (override the file with CK2SE_BUILD_CONFIG or --config <path>).
# Verbs: build, deploy, configure (reconfigure), show, help.

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$ModId = 'modid'
$ProjectDir = $PSScriptRoot

function Fail([string]$message) {
    [Console]::Error.WriteLine("[mod] ERROR: $message")
    exit 1
}

function Write-Info([string]$message) {
    Write-Host "[mod] $message"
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
        Fail 'cannot resolve %LOCALAPPDATA% for the mod build config; set CK2SE_BUILD_CONFIG to a file path or pass --config <path>.'
    }

    return (Join-Path (Join-Path $local 'CK2SE') ($ModId + '.build.json'))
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

        Fail "cannot read build config '$path': $($_.Exception.Message). Fix the file or run '.\mod.cmd configure'."
    }

    if ($null -eq $obj -or $obj -isnot [System.Management.Automation.PSCustomObject]) {
        if ($AllowInvalid) {
            return $null
        }

        Fail "build config '$path' must hold a JSON object; fix the file or run '.\mod.cmd configure'."
    }

    $config = @{ ck2seDir = ''; apiDir = ''; modsRoot = ''; dotnet = '' }
    foreach ($key in @('ck2seDir', 'apiDir', 'modsRoot', 'dotnet')) {
        $prop = $obj.PSObject.Properties[$key]
        if ($null -eq $prop -or $null -eq $prop.Value) {
            continue
        }

        if ($prop.Value -isnot [string]) {
            if ($AllowInvalid) {
                return $null
            }

            Fail "build config '$path': key '$key' must be a string path; fix the file or run '.\mod.cmd configure'."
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
    [void]$entries.Add('  "modId": ' + (ConvertTo-JsonString $ModId))
    foreach ($key in @('ck2seDir', 'apiDir', 'modsRoot', 'dotnet')) {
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

    foreach ($key in @('installDir', 'modsRoot', 'dotnet')) {
        $prop = $obj.PSObject.Properties[$key]
        if ($null -ne $prop -and $prop.Value -is [string] -and -not [string]::IsNullOrWhiteSpace($prop.Value)) {
            $result[$key] = $prop.Value
        }
    }

    return $result
}

function Get-ProjectFile {
    $files = @(Get-ChildItem -LiteralPath $ProjectDir -Filter '*.csproj' -File)
    if ($files.Count -ne 1) {
        Fail "expected one .csproj file in '$ProjectDir' (found $($files.Count))."
    }

    return $files[0].FullName
}

function Find-Dotnet([string]$flag, [hashtable]$existing, [hashtable]$userConfig) {
    $candidates = New-Object System.Collections.ArrayList
    if (-not [string]::IsNullOrWhiteSpace($flag)) {
        [void]$candidates.Add((Resolve-FullPath $flag '--dotnet'))
    }

    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_DOTNET)) {
        [void]$candidates.Add((Resolve-FullPath $env:CK2SE_DOTNET 'CK2SE_DOTNET'))
    }

    if ($null -ne $existing -and -not [string]::IsNullOrWhiteSpace($existing['dotnet'])) {
        [void]$candidates.Add($existing['dotnet'])
    }

    if ($null -ne $userConfig -and $userConfig.ContainsKey('dotnet')) {
        [void]$candidates.Add($userConfig['dotnet'])
    }

    $command = Get-Command dotnet.exe -ErrorAction SilentlyContinue
    if ($null -ne $command -and -not [string]::IsNullOrWhiteSpace($command.Source)) {
        [void]$candidates.Add($command.Source)
    }

    if (-not [string]::IsNullOrWhiteSpace($env:DOTNET_ROOT)) {
        [void]$candidates.Add((Join-Path $env:DOTNET_ROOT 'dotnet.exe'))
    }

    if (-not [string]::IsNullOrWhiteSpace($env:ProgramFiles)) {
        [void]$candidates.Add((Join-Path (Join-Path $env:ProgramFiles 'dotnet') 'dotnet.exe'))
    }

    foreach ($candidate in $candidates) {
        if (-not [string]::IsNullOrWhiteSpace($candidate) -and (Test-Path -LiteralPath $candidate -PathType Leaf)) {
            return (Resolve-FullPath $candidate 'dotnet')
        }
    }

    return ''
}

function Find-Ck2seCheckoutAbove {
    $dir = $ProjectDir
    while (-not [string]::IsNullOrWhiteSpace($dir)) {
        if (Test-Path -LiteralPath (Join-Path $dir 'ck2se.cmd') -PathType Leaf) {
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
        if (-not [string]::IsNullOrWhiteSpace($candidate) -and (Test-Path -LiteralPath $candidate -PathType Container)) {
            return (Resolve-FullPath $candidate 'CK2SE folder')
        }
    }

    return ''
}

function Test-ApiDir([string]$dir) {
    return (-not [string]::IsNullOrWhiteSpace($dir) -and (Test-Path -LiteralPath (Join-Path $dir 'Ck2Net.Api.dll') -PathType Leaf))
}

function Resolve-ApiDir([string]$flag, [string]$ck2seDir, [hashtable]$existing) {
    if (-not [string]::IsNullOrWhiteSpace($flag)) {
        $dir = Resolve-FullPath $flag '--api-dir'
        if (-not (Test-ApiDir $dir)) {
            Fail "Ck2Net.Api.dll was not found in '$dir' (--api-dir)."
        }

        return $dir
    }

    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_DIR)) {
        $dir = Resolve-FullPath $env:CK2SE_DIR 'CK2SE_DIR'
        if (Test-ApiDir $dir) {
            return $dir
        }
    }

    if ($null -ne $existing -and (Test-ApiDir $existing['apiDir'])) {
        return (Resolve-FullPath $existing['apiDir'] 'apiDir')
    }

    if (-not [string]::IsNullOrWhiteSpace($ck2seDir)) {
        if (Test-ApiDir $ck2seDir) {
            return $ck2seDir
        }

        foreach ($relative in @('plugins\managed', 'build\bin\Release\ck2net\managed', 'build\bin\Debug\ck2net\managed')) {
            $candidate = Join-Path $ck2seDir $relative
            if (Test-ApiDir $candidate) {
                return (Resolve-FullPath $candidate 'apiDir')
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

function Resolve-BuildApiDir([hashtable]$config) {
    if (-not [string]::IsNullOrWhiteSpace($env:CK2SE_DIR)) {
        $dir = Resolve-FullPath $env:CK2SE_DIR 'CK2SE_DIR'
        if (Test-ApiDir $dir) {
            return $dir
        }
    }

    if ($null -ne $config -and -not [string]::IsNullOrWhiteSpace($config['apiDir'])) {
        return (Resolve-FullPath $config['apiDir'] 'apiDir')
    }

    $root = Find-Ck2seCheckoutAbove
    if (-not [string]::IsNullOrWhiteSpace($root) -and
        (Test-Path -LiteralPath (Join-Path $root 'ck2net\gen') -PathType Container)) {
        $release = Join-Path $root 'build\bin\Release\ck2net\managed'
        if (Test-ApiDir $release) {
            return (Resolve-FullPath $release 'apiDir')
        }

        $debug = Join-Path $root 'build\bin\Debug\ck2net\managed'
        if (Test-ApiDir $debug) {
            return (Resolve-FullPath $debug 'apiDir')
        }

        return (Resolve-FullPath $release 'apiDir')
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
        Fail 'standard input is redirected; pass --yes to accept the discovered defaults or set the values with flags (--ck2se, --api-dir, --mods-root, --dotnet).'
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

            if ($word.StartsWith($option + '=')) {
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
            Fail "unknown option '$word' for '$verb'. Run '.\mod.cmd help'."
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
usage: mod.cmd <verb> [options]

Verbs:
  build                 build $ModId against the configured Ck2Net.Api (Release)
  deploy                build and copy the mod into the resolved CK2 mod folder
  configure             discover or prompt for the machine paths and write
                        %LOCALAPPDATA%\CK2SE\$ModId.build.json (alias: reconfigure)
  show                  print the config file path and its values
  help                  print this text

Options:
  --config <path>       use another build config file (default: CK2SE_BUILD_CONFIG,
                        else %LOCALAPPDATA%\CK2SE\$ModId.build.json)
  --ck2se <dir>         configure: CK2SE checkout or install folder (--ck2se >
                        CK2SE_INSTALL_DIR > saved ck2seDir > CK2SE checkout above
                        this project > user config installDir > Documents ck2se)
  --api-dir <dir>       configure: folder holding Ck2Net.Api.dll (--api-dir >
                        valid CK2SE_DIR > valid saved apiDir > resolved CK2SE
                        folder: itself, plugins\managed, build\bin\Release then
                        Debug\ck2net\managed)
  --mods-root <dir>     configure: CK2 mod folder (--mods-root > CK2SE_MODS_ROOT
                        > saved modsRoot > user config modsRoot > Documents\
                        Paradox Interactive\Crusader Kings II\mod)
  --dotnet <exe>        configure: dotnet.exe (--dotnet > CK2SE_DOTNET > saved
                        dotnet > user config dotnet > PATH > DOTNET_ROOT >
                        %ProgramFiles%\dotnet)
  --yes                 configure: accept the discovered defaults without prompting

A fresh clone on another machine needs no config file: run 'mod.cmd configure'
(interactive or with flags/--yes), then 'mod.cmd build' or 'mod.cmd deploy'.
build and deploy resolve the same paths as the project file and pass them to
MSBuild: Ck2NetApiDir = valid CK2SE_DIR > config apiDir > CK2SE checkout above
this project; ModsRoot = CK2SE_MODS_ROOT > config modsRoot > Documents default;
build config = --config > CK2SE_BUILD_CONFIG > %LOCALAPPDATA% default.
"@
}

function Invoke-Build([string]$verb, [bool]$deploy, [hashtable]$parsed) {
    $configPath = Get-ConfigPath (Get-Option $parsed '--config')
    $config = Read-BuildConfig $configPath

    $apiDir = Resolve-BuildApiDir $config
    if ([string]::IsNullOrWhiteSpace($apiDir)) {
        Fail "Ck2Net.Api.dll was not found. Run '.\mod.cmd configure' in this project, set CK2SE_DIR to the folder holding Ck2Net.Api.dll, or scaffold the mod with ck2se new-mod."
    }

    if (-not (Test-ApiDir $apiDir)) {
        Fail "Ck2Net.Api.dll was not found in '$apiDir'. Run '.\mod.cmd configure' to update the machine paths, set CK2SE_DIR to the folder holding Ck2Net.Api.dll, or pass -p:Ck2NetApiDir=<folder holding Ck2Net.Api.dll> to dotnet build."
    }

    $modsRoot = Resolve-BuildModsRoot $config
    if ($deploy -and [string]::IsNullOrWhiteSpace($modsRoot)) {
        Fail "could not resolve a CK2 mod folder. Run '.\mod.cmd configure' or set CK2SE_MODS_ROOT."
    }

    $dotnet = Find-Dotnet '' $config (Read-Ck2seUserConfig)
    if ([string]::IsNullOrWhiteSpace($dotnet)) {
        Fail 'The .NET SDK was not found (no dotnet.exe on PATH, DOTNET_ROOT or ProgramFiles\dotnet). Install the .NET 10 SDK or pass --dotnet to configure.'
    }

    $project = Get-ProjectFile
    $buildArgs = @(
        'build', $project, '-c', 'Release', '--nologo',
        "-p:Ck2NetBuildConfig=$configPath",
        "-p:Ck2NetApiDir=$apiDir"
    )
    if (-not [string]::IsNullOrWhiteSpace($modsRoot)) {
        $buildArgs += "-p:ModsRoot=$modsRoot"
    }

    if ($deploy) {
        $buildArgs += '-p:DeployMod=true'
    }

    & $dotnet @buildArgs
    $code = $LASTEXITCODE
    if ($code -ne 0) {
        exit $code
    }

    if ($deploy) {
        Write-Info "deployed '$ModId' into $modsRoot"
    }
}

function Invoke-Configure([hashtable]$parsed) {
    $yes = $parsed['switches'].ContainsKey('--yes') -or $parsed['switches'].ContainsKey('-y')
    $configPath = Get-ConfigPath (Get-Option $parsed '--config')
    $existing = Read-BuildConfig $configPath -AllowInvalid
    $userConfig = Read-Ck2seUserConfig

    $flagCk2se = Get-Option $parsed '--ck2se'
    $flagApiDir = Get-Option $parsed '--api-dir'
    $flagModsRoot = Get-Option $parsed '--mods-root'
    $flagDotnet = Get-Option $parsed '--dotnet'

    $ck2seDir = ''
    if (-not [string]::IsNullOrWhiteSpace($flagCk2se)) {
        $ck2seDir = Resolve-FullPath $flagCk2se '--ck2se'
        if (-not (Test-Path -LiteralPath $ck2seDir -PathType Container)) {
            Fail "the CK2SE folder '$ck2seDir' does not exist (--ck2se)."
        }
    }

    if ([string]::IsNullOrWhiteSpace($ck2seDir) -and [string]::IsNullOrWhiteSpace($flagApiDir)) {
        $defaultCk2se = Find-Ck2seDir $existing $userConfig
        $answer = Ask-OrUse 'CK2SE folder (checkout or install)' '' $defaultCk2se $yes
        if (-not [string]::IsNullOrWhiteSpace($answer)) {
            $ck2seDir = Resolve-FullPath $answer 'CK2SE folder'
            if (-not (Test-Path -LiteralPath $ck2seDir -PathType Container)) {
                Fail "the CK2SE folder '$ck2seDir' does not exist."
            }
        }
    }

    if ([string]::IsNullOrWhiteSpace($ck2seDir)) {
        $ck2seDir = Find-Ck2seDir $existing $userConfig
    }

    $apiDir = Resolve-ApiDir $flagApiDir $ck2seDir $existing
    if ([string]::IsNullOrWhiteSpace($apiDir)) {
        if (-not [string]::IsNullOrWhiteSpace($ck2seDir)) {
            Fail "Ck2Net.Api.dll was not found under the CK2SE folder '$ck2seDir' (looked in plugins\managed and build\bin\<Config>\ck2net\managed). Build the CK2SE host (ck2se host) or pass --api-dir <folder holding Ck2Net.Api.dll>."
        }

        Fail 'Ck2Net.Api.dll was not found. Pass --ck2se <CK2SE checkout or install folder> or --api-dir <folder holding Ck2Net.Api.dll>.'
    }

    $modsRoot = Resolve-ModsRoot $flagModsRoot $existing $userConfig
    if ([string]::IsNullOrWhiteSpace($flagModsRoot)) {
        $modsRoot = Ask-OrUse 'CK2 mod folder' '' $modsRoot $yes
    }

    $modsRoot = Resolve-FullPath $modsRoot 'CK2 mod folder'
    if ([string]::IsNullOrWhiteSpace($modsRoot)) {
        Fail 'a CK2 mod folder is required; pass --mods-root <dir>.'
    }

    $dotnet = Find-Dotnet $flagDotnet $existing $userConfig
    if ([string]::IsNullOrWhiteSpace($dotnet)) {
        Fail 'The .NET SDK was not found (no dotnet.exe on PATH, DOTNET_ROOT or ProgramFiles\dotnet). Install the .NET 10 SDK or pass --dotnet <path to dotnet.exe>.'
    }

    $config = @{
        ck2seDir = $ck2seDir
        apiDir = $apiDir
        modsRoot = $modsRoot
        dotnet = $dotnet
    }
    Save-BuildConfig $configPath $config

    Write-Info "config:   $configPath"
    Write-Info "ck2seDir: $ck2seDir"
    Write-Info "apiDir:   $apiDir"
    Write-Info "modsRoot: $modsRoot"
    Write-Info "dotnet:   $dotnet"
    Write-Info 'wrote the mod build config; run .\mod.cmd build or .\mod.cmd deploy'
}

function Invoke-Show([hashtable]$parsed) {
    $configPath = Get-ConfigPath (Get-Option $parsed '--config')
    $config = Read-BuildConfig $configPath
    Write-Info "project:  $(Get-ProjectFile)"
    if ($null -eq $config) {
        Write-Info "config:   $configPath (missing; run .\mod.cmd configure)"
        exit 0
    }

    Write-Info "config:   $configPath"
    Write-Info "ck2seDir: $($config['ck2seDir'])"
    Write-Info "apiDir:   $($config['apiDir'])"
    Write-Info "modsRoot: $($config['modsRoot'])"
    Write-Info "dotnet:   $($config['dotnet'])"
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
        $parsed = Parse-Arguments $rest @('--ck2se', '--api-dir', '--mods-root', '--dotnet', '--config') @('--yes', '-y') $verb
        Invoke-Configure $parsed
        exit 0
    }
    'reconfigure' {
        $parsed = Parse-Arguments $rest @('--ck2se', '--api-dir', '--mods-root', '--dotnet', '--config') @('--yes', '-y') $verb
        Invoke-Configure $parsed
        exit 0
    }
    'show' {
        $parsed = Parse-Arguments $rest @('--config') @() $verb
        Invoke-Show $parsed
        exit 0
    }
    default {
        Fail "unknown verb '$verb'. Run '.\mod.cmd help'."
    }
}
