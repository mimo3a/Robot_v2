# Builds the firmware with the ST tools that VS Code installs. Never flashes the board.
# Usage: ./build.ps1 [-Preset Debug|Release|G0|FaultInject|Measure]
param([ValidateSet('Debug', 'Release', 'G0', 'FaultInject', 'Measure')][string]$Preset = 'Debug')

$bundles = Join-Path $env:LOCALAPPDATA 'stm32cube\bundles'
foreach ($tool in 'gnu-tools-for-stm32\13.3*', 'cmake\4.*', 'ninja\1.*') {
    $bin = Get-Item (Join-Path $bundles "$tool\bin") -ErrorAction SilentlyContinue | Select-Object -Last 1
    if (-not $bin) {
        Write-Host "Not found: $bundles\$tool. Install the STM32Cube extension for VS Code."
        exit 1
    }
    # First in PATH: another arm-none-eabi-gcc on this computer may be too old.
    $env:PATH = "$bin;$env:PATH"
}

Push-Location $PSScriptRoot
try {
    cmake --preset $Preset
    if ($LASTEXITCODE -eq 0) { cmake --build --preset $Preset }
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
