# Register the deployed player for the current user. File defaults remain under OS control.
[CmdletBinding()]
param(
    [string]$Executable = (Join-Path (Split-Path $PSScriptRoot -Parent) 'dist\ClipPlay.exe'),
    [ValidateSet('auto', 'zh', 'en')]
    [string]$Language = 'auto'
)

$ErrorActionPreference = 'Stop'
$player = Get-Item -LiteralPath $Executable
if ($player.PSIsContainer -or $player.Name -ne 'ClipPlay.exe') {
    throw 'Select a deployed ClipPlay.exe.'
}

$chineseName = [string][char]0x526A + [char]0x64AD
$oldDisplayName = 'ClipPlay / ' + $chineseName
if ($Language -eq 'auto') {
    $Language = if ((Get-UICulture).TwoLetterISOLanguageName -eq 'zh') { 'zh' } else { 'en' }
}
$displayName = if ($Language -eq 'zh') { $chineseName } else { 'ClipPlay' }
$icon = '"{0}",0' -f $player.FullName
$command = '"{0}" "%1"' -f $player.FullName
$classes = 'Software\Classes'
$application = "$classes\Applications\ClipPlay.exe"
$capabilities = 'Software\ClipPlay\Capabilities'

# Keep the earlier registration name and ProgID so existing user choices still work.
$registrationName = 'QtVideoPlayer'
$progId = 'QtVideoPlayer.Video'
$progKey = "$classes\$progId"
$extensions = '.mp4', '.mkv', '.avi', '.mov', '.wmv', '.flv', '.webm', '.ts', '.m2ts',
              '.mpg', '.mpeg', '.3gp', '.rm', '.rmvb', '.vob', '.m4v', '.ogv', '.asf'

function Set-UserRegistryValue($Path, $Name, $Value, $Kind = 'String') {
    $key = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($Path)
    try {
        $key.SetValue($Name, $Value, [Microsoft.Win32.RegistryValueKind]$Kind)
    } finally {
        $key.Dispose()
    }
}

Set-UserRegistryValue $progKey '' 'Video file'
Set-UserRegistryValue "$progKey\DefaultIcon" '' $icon
Set-UserRegistryValue "$progKey\shell\open\command" '' $command
Set-UserRegistryValue $application 'FriendlyAppName' $displayName
Set-UserRegistryValue "$application\DefaultIcon" '' $icon
Set-UserRegistryValue "$application\shell\open\command" '' $command
Set-UserRegistryValue $capabilities 'ApplicationName' $displayName
Set-UserRegistryValue $capabilities 'ApplicationIcon' $icon
Set-UserRegistryValue $capabilities 'ApplicationDescription' 'Local video playback and clip editing'

foreach ($extension in $extensions) {
    Set-UserRegistryValue "$classes\$extension\OpenWithProgids" $progId ([byte[]]@()) 'None'
    Set-UserRegistryValue "$application\SupportedTypes" $extension ''
    if ($extension -ne '.ts') {
        Set-UserRegistryValue "$capabilities\FileAssociations" $extension $progId
    }
}
Set-UserRegistryValue 'Software\RegisteredApplications' $registrationName $capabilities

$legacyPath = "$classes\Applications\VideoPlayer.exe"
$legacy = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($legacyPath)
if ($legacy) {
    try {
        $legacyName = 'Qt ' + [char]0x89C6 + [char]0x9891 + [char]0x64AD + [char]0x653E + [char]0x5668
        if ($legacy.GetValue('FriendlyAppName') -in @($legacyName, $oldDisplayName, $chineseName, 'ClipPlay')) {
            Set-UserRegistryValue $legacyPath 'FriendlyAppName' $displayName
            Set-UserRegistryValue $legacyPath 'NoOpenWith' ''
            Set-UserRegistryValue "$legacyPath\DefaultIcon" '' $icon
            Set-UserRegistryValue "$legacyPath\shell\open\command" '' $command
        }
    } finally {
        $legacy.Dispose()
    }
}

if (-not ('ClipPlayShell' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class ClipPlayShell
{
    [DllImport("shell32.dll")]
    public static extern void SHChangeNotify(int eventId, uint flags, IntPtr item1, IntPtr item2);
}
'@
}
[ClipPlayShell]::SHChangeNotify(0x08000000, 0, [IntPtr]::Zero, [IntPtr]::Zero)
Write-Output "Registered $displayName for the current user."
