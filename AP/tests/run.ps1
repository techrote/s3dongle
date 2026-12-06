$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force $build | Out-Null
$clang = 'C:\Program Files\LLVM\bin\clang.exe'
& $clang -std=c11 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -fuse-ld=lld -Xlinker /entry:test_main -Xlinker /subsystem:console -I (Join-Path $PSScriptRoot 'mocks') -I (Join-Path $PSScriptRoot '..\firmware\components\tinyusb_dongle\include') (Join-Path $PSScriptRoot 'flow_control.c') -o (Join-Path $build 'flow_control.exe')
if ($LASTEXITCODE -ne 0) { throw 'Host test compilation failed' }
& (Join-Path $build 'flow_control.exe')
if ($LASTEXITCODE -ne 0) { throw "Flow-control regression failed at source line $LASTEXITCODE" }
Write-Host 'PASS: production USB retention/reset/suspend ownership and Wi-Fi retry deadlines/cancellation'
& $clang -std=c11 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -fuse-ld=lld -Xlinker /entry:test_main -Xlinker /subsystem:console (Join-Path $PSScriptRoot 'pacing.c') -o (Join-Path $build 'pacing.exe')
if ($LASTEXITCODE -ne 0) { throw 'Pacing test compilation failed' }
& (Join-Path $build 'pacing.exe')
if ($LASTEXITCODE -ne 0) { throw "Pacing regression failed at source line $LASTEXITCODE" }
Write-Host 'PASS: independent pacing budgets, sustained rate, burst bound, readiness ownership, idle/refill/reset and disabled mode'
& $clang -std=c11 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -fuse-ld=lld -Xlinker /entry:test_main -Xlinker /subsystem:console (Join-Path $PSScriptRoot 'clock_button.c') -o (Join-Path $build 'clock_button.exe')
if ($LASTEXITCODE -ne 0) { throw 'Clock button test compilation failed' }
& (Join-Path $build 'clock_button.exe')
if ($LASTEXITCODE -ne 0) { throw "Clock button regression failed at source line $LASTEXITCODE" }
Write-Host 'PASS: BOOT clock cycle, press/release debounce, held/startup button and timer rollover'
