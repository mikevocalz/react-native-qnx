"""Real flattened trees test the hardware gate before privileged initialization."""
from pathlib import Path
import subprocess
import sys
import tempfile

BASE = '''/dts-v1/;
/ {
 #address-cells = <2>; #size-cells = <2>;
 interrupt-controller@c000000 {
  compatible = "arm,gic-v3";
  reg = <0 0xc000000 0 0x40000 0 0xc100000 0 0x200000 0 0x10200a80 0 0x50>;
 };
 timer {
  compatible = "arm,armv8-timer";
  clock-frequency = <13000000>;
  interrupts = <1 13 8 1 14 8 1 11 8 1 10 8>;
 };
 serial@11002000 {
  compatible = "mediatek,mt6577-uart";
  reg = <0 0x11002000 0 0x1000>;
 };
};
'''

cases = [
 (BASE, '0x11002000', 0),
 (BASE.replace('0x11002000', '0x11003000'), '0x11003000', 0),
 (BASE, '0x11003000', 1),
 (BASE, '0xdeadbeef', 1),
 (BASE.replace('0xc100000', '0xc200000'), '0x11002000', 1),
 (BASE.replace('0x200000', '0x100000'), '0x11002000', 1),
 (BASE.replace('<13000000>', '<24000000>'), '0x11002000', 1),
 (BASE.replace('1 11 8', '1 12 8'), '0x11002000', 1),
 (BASE.replace('arm,gic-v3', 'arm,cortex-a15-gic'), '0x11002000', 1),
 (BASE.replace('arm,armv8-timer', 'other,timer'), '0x11002000', 1),
 (BASE.replace('0x1000>', '0x100>'), '0x11002000', 1),
]
for compatible in ['arm,gic-v3', 'arm,armv8-timer', 'mediatek,mt6577-uart']:
 for status, expected in [('okay', 0), ('ok', 0), ('disabled', 1), ('reserved', 1)]:
  cases.append((BASE.replace(f'compatible = "{compatible}";',
                            f'compatible = "{compatible}"; status = "{status}";'),
                '0x11002000', expected))
# Duplicate controllers are ambiguous and must never initialize either one.
cases.append((BASE.replace(' timer {', ' extra { compatible = "arm,gic-v3"; }; timer {'),
              '0x11002000', 1))
with tempfile.TemporaryDirectory() as tmp:
 blob = Path(tmp) / 'platform.dtb'
 for i, (source, uart, expected) in enumerate(cases):
  subprocess.run(['dtc', '-q', '-I', 'dts', '-O', 'dtb', '-o', blob, '-'],
                 input=source, text=True, check=True)
  result = subprocess.run([sys.argv[1], str(blob), uart])
  assert result.returncode == expected, (i, result.returncode, expected)
 blob.write_bytes(b'bad tree')
 assert subprocess.run([sys.argv[1], str(blob), '0x11002000']).returncode == 1
print(f'{len(cases) + 1} platform DTB cases passed')
