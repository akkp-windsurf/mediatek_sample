# MediaTek Clock and Power Management Test Suite

This directory contains comprehensive unit tests for the MediaTek clock and power management sample codebase using the Linux kernel's KUnit testing framework.

## Overview

The test suite covers five main categories of functionality:

1. **Clock Gate Management Tests** (`clk-gate-test.c`)
2. **Power Domain Validation Tests** (`pd-validation-test.c`) 
3. **Hardware Monitoring Tests** (`hw-monitoring-test.c`)
4. **Platform Driver Integration Tests** (`platform-driver-test.c`)
5. **Suspend/Resume Tests** (`suspend-resume-test.c`)
6. **GENPD Notification Tests** (`genpd-notification-test.c`)

## Test Architecture

### Common Test Infrastructure

- **`test-common.h/c`**: Provides mock implementations for regmap operations, platform devices, and generic power domains
- **Mock Regmap**: Simulates hardware register access without requiring actual hardware
- **Mock Platform Device**: Simulates platform device probe and IRQ handling
- **Mock GENPD**: Simulates generic power domain operations and notifications

### Test Categories

#### 1. Clock Gate Management Tests
Tests the core `mtk_clk_gate` functionality:
- `mtk_clk_register_gates()` function registration with Common Clock Framework
- Different clock operations: `mtk_clk_gate_ops_setclr`, `mtk_clk_gate_ops_hwv`, `mtk_clk_mm_gate_ops`, `mtk_clk_gate_ops_dummy`
- Regmap interface integration for register access
- Clock gate structure initialization and validation

#### 2. Power Domain Validation Tests
Tests the `pdchk_ops` framework:
- `get_pd_pwr_status()` function with all 106 power domains from the `pd_pwr_sta[]` array
- MTCMOS validation using the `off_mtcmos_id[]` array for suspend checking
- `pdchk_mt6993_ops` structure function pointers
- Power domain name resolution and validation logic

#### 3. Hardware Monitoring Tests
Tests error detection and IRQ handling mechanisms:
- `pdchk_hwv_irq_handler()` for both `hwv_irq` and `hfrp_hwv_irq` interrupts
- `check_hwv_irq_sta()` function for hardware violation timeout scenarios
- Hardware violation timeout detection with `HWV_INT_TIMEOUT_TRIGGER` patterns
- Register access error handling and regmap integration

#### 4. Platform Driver Integration Tests
Tests MT6993 platform-specific implementations:
- `pd_chk_mt6993_probe()` and `clk_chk_mt6993_probe()` functions
- Device tree compatibility with `"mediatek,mt6993-pdchk"` and `"mediatek,mt6993-clkchk"` compatible strings
- `clkchk_mt6993_ops` and `pdchk_mt6993_ops` structure function pointers
- Platform driver registration and IRQ configuration

#### 5. Suspend/Resume Tests
Tests power management integration:
- `pdchk_dev_pm_suspend()` validation logic that checks all power domains are off before allowing system suspend
- Power domain restoration during system resume via `pdchk_dev_pm_resume()`
- Suspend blocking when power domains remain active
- Atomic counter management for suspend/resume state tracking

#### 6. GENPD Notification Tests
Tests Generic Power Domain notification handling:
- `mtk_pd_dbg_dump()` callback for all GENPD events: `GENPD_NOTIFY_PRE_ON`, `GENPD_NOTIFY_PRE_OFF`, `GENPD_NOTIFY_ON`, `GENPD_NOTIFY_OFF`
- Power domain state transitions and event sequencing
- Debug dump and log dump functionality during power state changes
- Power event tracing integration

## Building and Running Tests

### Prerequisites

- Linux kernel source tree with KUnit support
- MediaTek clock driver dependencies configured

### Configuration

1. Enable KUnit and MediaTek clock tests in kernel configuration:
```bash
# Using menuconfig
make menuconfig
# Navigate to: Kernel hacking -> Kernel Testing and Coverage -> KUnit
# Enable: CONFIG_KUNIT=y
# Navigate to: Device Drivers -> Common Clock Framework -> MediaTek Clock Tests
# Enable: CONFIG_CLK_MEDIATEK_TESTS=y and all sub-options
```

2. Or use the provided `.kunitconfig`:
```bash
cp drivers/clk/mediatek/tests/.kunitconfig .kunitconfig
```

### Building Tests

```bash
# Build all MediaTek clock tests
make M=drivers/clk/mediatek/tests

# Or build specific test modules
make M=drivers/clk/mediatek/tests clk-gate-test.o
make M=drivers/clk/mediatek/tests pd-validation-test.o
# ... etc
```

### Running Tests

#### Using KUnit Test Runner (Recommended)

```bash
# Run all MediaTek clock tests
./tools/testing/kunit/kunit.py run --kunitconfig=drivers/clk/mediatek/tests/.kunitconfig

# Run specific test suite
./tools/testing/kunit/kunit.py run --kunitconfig=drivers/clk/mediatek/tests/.kunitconfig mtk-clk-gate

# Run with verbose output
./tools/testing/kunit/kunit.py run --kunitconfig=drivers/clk/mediatek/tests/.kunitconfig --raw_output
```

#### Manual Module Loading

```bash
# Load test modules manually (if built as modules)
insmod drivers/clk/mediatek/tests/test-common.ko
insmod drivers/clk/mediatek/tests/clk-gate-test.ko
insmod drivers/clk/mediatek/tests/pd-validation-test.ko
insmod drivers/clk/mediatek/tests/hw-monitoring-test.ko
insmod drivers/clk/mediatek/tests/platform-driver-test.ko
insmod drivers/clk/mediatek/tests/suspend-resume-test.ko
insmod drivers/clk/mediatek/tests/genpd-notification-test.ko

# Check test results in kernel log
dmesg | grep -E "(kunit|mtk-)"
```

## Test Coverage

### Power Domains Tested
- All 106 power domains defined in the `pd_pwr_sta[]` array
- SPM (System Power Manager) power domains: CONN, APIFR_IO, PERI, AUDIO, etc.
- MMPC (Multimedia Power Controller) domains: IMG_*, VDE*, VEN*, CAM_*, DISP_*, etc.

### Clock Operations Tested
- `mtk_clk_gate_ops_setclr`: Standard set/clear register operations
- `mtk_clk_gate_ops_hwv`: Hardware voting operations
- `mtk_clk_mm_gate_ops`: Multimedia-specific gate operations  
- `mtk_clk_gate_ops_dummy`: Dummy operations for testing

### IRQ Handling Tested
- `hwv_irq`: Hardware voting IRQ handling
- `hfrp_hwv_irq`: High-frequency hardware voting IRQ handling
- Timeout detection with `HWV_INT_TIMEOUT_TRIGGER` (0x07FD07FD)

### GENPD Events Tested
- `GENPD_NOTIFY_PRE_ON`: Before power domain turns on
- `GENPD_NOTIFY_PRE_OFF`: Before power domain turns off  
- `GENPD_NOTIFY_ON`: After power domain turns on
- `GENPD_NOTIFY_OFF`: After power domain turns off

## Mock Strategy

### Regmap Mocking
- Simulates hardware register read/write operations
- Configurable return values for error testing
- Register value tracking for validation
- No actual hardware access required

### Platform Device Mocking
- Simulates device tree integration
- Mock IRQ assignment and handling
- Platform driver probe simulation
- Device node creation for testing

### GENPD Mocking
- Simulates generic power domain operations
- Power state tracking and validation
- Device list management for power domains
- Usage count simulation for suspend/resume testing

## Integration with Kernel Frameworks

### Common Clock Framework Integration
- Tests proper registration with `clk_register()` APIs
- Validates clock operation callbacks
- Tests clock hierarchy and parent-child relationships
- Verifies clock enable/disable functionality

### Generic Power Domain Framework Integration  
- Tests GENPD notification registration and handling
- Validates power domain state management
- Tests device attachment to power domains
- Verifies suspend/resume integration

### Platform Driver Framework Integration
- Tests platform driver registration and probe functions
- Validates device tree compatible string matching
- Tests IRQ resource management
- Verifies regmap syscon integration

## Debugging Test Failures

### Common Issues

1. **Missing Dependencies**: Ensure all required kernel config options are enabled
2. **Build Errors**: Check that MediaTek clock driver headers are accessible
3. **Runtime Failures**: Use `--raw_output` flag with kunit.py for detailed logs
4. **Mock Issues**: Verify mock data initialization in test setup functions

### Debug Output

```bash
# Enable verbose KUnit output
echo 1 > /sys/kernel/debug/kunit/verbose

# Check specific test results
cat /sys/kernel/debug/kunit/mtk-clk-gate/results
cat /sys/kernel/debug/kunit/mtk-pd-validation/results
```

## Contributing

When adding new tests:

1. Follow existing naming conventions (`test_*` functions)
2. Use appropriate mock objects from `test-common.h`
3. Add test cases to the relevant test suite
4. Update this README with new test descriptions
5. Ensure tests are deterministic and don't depend on timing

## License

All test files are licensed under GPL-2.0-only, consistent with the Linux kernel licensing.
