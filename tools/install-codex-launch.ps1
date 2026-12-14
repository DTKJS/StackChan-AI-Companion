# Register a launch event, not a startup entry or a periodic watcher. No admin token.
param([switch]$Remove)
$ErrorActionPreference = 'Stop'
$taskName = 'StackChan-Codex-OnDemand'
$user = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$svc = New-Object -ComObject 'Schedule.Service'
$svc.Connect()
$folder = $svc.GetFolder('\')
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $env:USERPROFILE '.cache\codex-runtimes\codex-primary-runtime\dependencies\python\pythonw.exe'
$entry = Join-Path $root 'bridge\bridge.py'
$argsLine = '-E -s -B "' + $entry + '" --desktop'
$existing = $folder.GetTasks(1) | Where-Object Name -eq $taskName
if ($existing) {
    $action = $existing.Definition.Actions.Item(1)
    if ($action.Path -ne $exe -or $action.Arguments -ne $argsLine) { throw 'Existing task belongs to another installation.' }
}
if ($Remove) {
    if ($existing) { $folder.DeleteTask($taskName, 0) }
    return
}
foreach ($path in $exe, $entry, "$root\bridge\desktop.py", "$root\bridge\display.py", "$root\.build\python\serial") {
    if (!(Test-Path -LiteralPath $path)) { throw "Missing dependency: $path" }
}
$log = 'Microsoft-Windows-AppModel-Runtime/Admin'
$xpath = "*[System[EventID=201] and EventData[Data[@Name='ApplicationName']='OpenAI.Codex_2p2nqsd0c76g0!App']]"
if (!(Get-WinEvent -ListLog $log).IsEnabled) { throw 'AppModel log not enabled.' }
$task = $svc.NewTask(0)
$task.RegistrationInfo.Description = 'Start the StackChan USB and Bluetooth bridge when the Codex desktop app opens. The bridge exits when both Codex and DSH quit.'
$task.Principal.UserId = $user
$task.Principal.LogonType = 3  # interactive token
$task.Principal.RunLevel = 0  # normal user
$task.Settings.DisallowStartIfOnBatteries = $false
$task.Settings.StopIfGoingOnBatteries = $false
$task.Settings.ExecutionTimeLimit = 'PT0S'
$task.Settings.MultipleInstances = 2  # ignore duplicate activations
$task.Settings.AllowDemandStart = $true
$trigger = $task.Triggers.Create(0)  # TASK_TRIGGER_EVENT
$trigger.Subscription = "<QueryList><Query Id='0' Path='$log'><Select Path='$log'>$xpath</Select></Query></QueryList>"
$act = $task.Actions.Create(0)
$act.Path = $exe
$act.Arguments = $argsLine
$act.WorkingDirectory = $root
$installed = $folder.RegisterTaskDefinition($taskName,$task,6,$user,$null,3)
$installed | Select-Object Name,Enabled,State
$installed.Definition.Triggers.Item(1).Subscription
