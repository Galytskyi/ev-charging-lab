# The Windows part of tools/service-start.sh and tools/service-stop.sh:
# starts the service in a console of its own and stops it by its process id.
#
# Why a console of its own: the service switches the code page of its
# console to UTF-8 while it runs. In a console of its own that change never
# reaches the console of the caller, even when the service has to be ended
# by force and cannot put the old code page back. A console of its own also
# lets this script send Ctrl+Break to the service alone.
#
# Why Ctrl+Break and not Ctrl+C: a process may be started with Ctrl+C turned
# off, and its children inherit that; Ctrl+Break cannot be turned off that
# way. The service takes either of them as a request to stop: it closes the
# port, writes its last log line and exits with code 0.
#
# Usage (the shell scripts call it; paths are Windows paths):
#
#   powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File
#     tools/service-windows.ps1 start <program> <folder> <log> <error log> <result>
#       Starts <program> in <folder> with a hidden console of its own; its
#       standard output goes to <log>, its error output to <error log>. The
#       environment is the one of the caller. Writes the process id, or the
#       reason of a failure, to the file <result>.
#
#       The service inherits the standard handles of this script, so the
#       caller gives it no pipe (a pipe would stay open until the service
#       ends, and the caller would wait for it): the output of this action
#       goes to the file <result>, which the script closes itself.
#
#   ... tools/service-windows.ps1 stop <process id> <program>
#       Sends Ctrl+Break to the process, but only when its program file is
#       <program>; a process id that now belongs to another program is left
#       alone.
#
#   ... tools/service-windows.ps1 kill <process id> <program>
#       Ends the process at once, with the same check of its program file.
#
#   ... tools/service-windows.ps1 alive <process id> <program>
#       Only the check: exit code 0 when the process runs <program>.
##   ... tools/service-windows.ps1 name <process id>
#       Prints the name and the program file of any process, in UTF-8, to
#       say who holds a port.
#
# Exit codes: 0 done; 1 the action failed (the message says why); 2 wrong
# arguments; 3 no process with that id runs <program>.
#
# The file holds only ASCII, since Windows PowerShell reads a file without
# a byte order mark in the code page of the system.

$ErrorActionPreference = 'Stop'

# Returns the process with the id $ProcessId when it runs the program file
# $Program, or $null: a process id is used again by Windows after its
# process ends, so the id alone does not say that the process is ours.
function Get-OwnProcess([int] $ProcessId, [string] $Program)
{
    $process = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
    if ($null -eq $process)
    {
        return $null
    }

    $expected = [System.IO.Path]::GetFullPath($Program)
    $actual = $process.Path
    if ($null -eq $actual -or -not [string]::Equals($actual, $expected, [System.StringComparison]::OrdinalIgnoreCase))
    {
        return $null
    }

    return $process
}

# Sends Ctrl+Break to every process of the console of the process
# $ProcessId. The script leaves its own console, joins that one, keeps
# itself from being stopped by the event, sends it and leaves again.
function Send-CtrlBreak([int] $ProcessId)
{
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;

public static class EvcConsoleBreak
{
    public delegate bool ConsoleHandler(uint controlType);

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool FreeConsole();

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool AttachConsole(uint processId);

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool SetConsoleCtrlHandler(ConsoleHandler handler, bool add);

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GenerateConsoleCtrlEvent(uint controlEvent, uint processGroupId);

    const uint CtrlBreakEvent = 1;

    // Kept in a field, so the collector does not free the handler while
    // Windows may still call it.
    static readonly ConsoleHandler ignore = delegate(uint controlType) { return true; };

    // Returns 0 when the event was sent, otherwise the Windows error code.
    public static int Send(uint processId)
    {
        FreeConsole();
        if (!AttachConsole(processId))
        {
            return Marshal.GetLastWin32Error();
        }

        SetConsoleCtrlHandler(ignore, true);
        int error = 0;
        if (!GenerateConsoleCtrlEvent(CtrlBreakEvent, 0))
        {
            error = Marshal.GetLastWin32Error();
        }

        // The event reaches this process too, on a thread of its own; wait
        // for it before the handler is gone.
        Thread.Sleep(500);
        FreeConsole();
        return error;
    }
}
'@
    return [EvcConsoleBreak]::Send([uint32] $ProcessId)
}

if ($args.Count -lt 1)
{
    [Console]::Error.WriteLine('usage: service-windows.ps1 start|stop|kill|alive|name <arguments>')
    exit 2
}

$action = $args[0]
switch ($action)
{
    'start'
    {
        if ($args.Count -ne 6)
        {
            [Console]::Error.WriteLine('usage: service-windows.ps1 start <program> <folder> <log> <error log> <result>')
            exit 2
        }

        $result = $args[5]
        try
        {
            $process = Start-Process -FilePath $args[1] -WorkingDirectory $args[2] `
                -RedirectStandardOutput $args[3] -RedirectStandardError $args[4] `
                -WindowStyle Hidden -PassThru
        }
        catch
        {
            [System.IO.File]::WriteAllText($result, "$($_.Exception.Message)`n")
            exit 1
        }

        [System.IO.File]::WriteAllText($result, "$($process.Id)`n")
        exit 0
    }

    'name'
    {
        if ($args.Count -ne 2)
        {
            [Console]::Error.WriteLine('usage: service-windows.ps1 name <process id>')
            exit 2
        }

        $process = Get-Process -Id ([int] $args[1]) -ErrorAction SilentlyContinue
        if ($null -eq $process)
        {
            exit 3
        }

        $text = "$($process.ProcessName), $($process.Path)"
        # Bytes in UTF-8 go straight to the standard output: changing the
        # encoding of the console would change the code page of the
        # console of the caller.
        $bytes = [System.Text.Encoding]::UTF8.GetBytes($text)
        $output = [Console]::OpenStandardOutput()
        $output.Write($bytes, 0, $bytes.Length)
        $output.Flush()
        exit 0
    }

    { $_ -in 'stop', 'kill', 'alive' }
    {
        if ($args.Count -ne 3)
        {
            [Console]::Error.WriteLine("usage: service-windows.ps1 $action <process id> <program>")
            exit 2
        }

        $processId = [int] $args[1]
        $process = Get-OwnProcess $processId $args[2]
        if ($null -eq $process)
        {
            [Console]::Error.WriteLine("no process $processId runs $($args[2])")
            exit 3
        }

        if ($action -eq 'alive')
        {
            exit 0
        }

        if ($action -eq 'kill')
        {
            $process.Kill()
            exit 0
        }

        $errorCode = Send-CtrlBreak $processId
        if ($errorCode -ne 0)
        {
            [Console]::Error.WriteLine("cannot send Ctrl+Break to process ${processId}: Windows error $errorCode")
            exit 1
        }

        exit 0
    }

    default
    {
        [Console]::Error.WriteLine("unknown action `"$action`"; use start, stop, kill, alive or name")
        exit 2
    }
}
