#!/bin/sh
# Lists the errors the NVIDIA driver put in the Windows event log since a time.  usage: gpu_errors.sh <seconds back>
powershell.exe -NoProfile -Command "\$e = @(Get-WinEvent -FilterHashtable @{LogName='System'; ProviderName='nvlddmkm'; StartTime=(Get-Date).AddSeconds(-$1)} -ErrorAction SilentlyContinue); 'GPU errors: ' + \$e.Count; \$e | ForEach-Object { '  ' + \$_.TimeCreated.ToString('HH:mm:ss.f') + ' id ' + \$_.Id }"
