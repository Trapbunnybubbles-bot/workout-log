# Schematic review checklist

Starter list. Edit it to match your own rules; the schematic reviewer runs every
item here. Keep the IDs stable so that reports can be compared.

## Power
- **PWR-1** Every supply pin is connected, and its rail is within the recommended operating range, including regulator tolerance.
- **PWR-2** Every supply pin has the decoupling its datasheet asks for (value and count).
- **PWR-3** Bulk capacitance and regulator input/output capacitors meet the datasheet, including voltage rating and DC-bias derating.
- **PWR-4** Estimated load on each rail is within the regulator's current and thermal limits.
- **PWR-5** Feedback dividers give the intended output voltage.
- **PWR-6** Power sequencing requirements are met; no I/O is driven while its device is unpowered.
- **PWR-7** All ground and exposed-pad pins are connected as specified.

## Signals
- **SIG-1** Driver VOH/VOL satisfy receiver VIH/VIL on every connection between parts, in both directions.
- **SIG-2** No pin can exceed its recommended input voltage, including 5 V tolerance.
- **SIG-3** Open-drain and open-collector nets have a pull-up to the right rail. I2C value suits bus speed, capacitance and sink current.
- **SIG-4** No input is left floating; unused pins are handled as the datasheet says.
- **SIG-5** No net has two push-pull drivers, and no net has only one pin unless marked no-connect.
- **SIG-6** TX/RX, MISO/MOSI and differential pairs are the right way round.
- **SIG-7** Devices sharing an I2C bus have unique addresses; each SPI device has its own chip select.

## Control and configuration
- **CFG-1** Reset, enable and boot/strap pins have a defined state at power-up.
- **CFG-2** Each strap gives the intended configuration and is not disturbed by other loads on the net.
- **CFG-3** Crystal load capacitors match the crystal and the stray capacitance assumed.

## Interfaces and protection
- **IO-1** External connectors have suitable ESD, overcurrent and reverse-polarity protection.
- **IO-2** Inductive loads have a flyback path; MOSFET gates have a defined off state.
- **IO-3** LED and other current-limited loads have correct resistor values.

## Parts and test
- **DFT-1** Symbol pin numbers match the datasheet pinout for the exact package ordered.
- **DFT-2** Programming/debug header and test points on rails, resets and key buses are present.
