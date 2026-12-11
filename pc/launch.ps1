# Start a program through WMI, so its parent is the WMI service and not
# whatever ran this script. Used by start.cmd: the Claude app closes the
# programs it started when it updates itself (2026-12-11 06:00), and the
# status light must not go down with it.
param([string]$exe, [string]$script)
$r = Invoke-CimMethod -ClassName Win32_Process -MethodName Create -Arguments @{
    CommandLine      = "`"$exe`" -I `"$script`""
    CurrentDirectory = (Split-Path -Parent $script)
}
if ($r.ReturnValue -ne 0) { exit 1 }
