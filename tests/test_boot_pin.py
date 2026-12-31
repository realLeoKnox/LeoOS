"""Exercise the firmware PIN generator with deterministic random samples."""
from pathlib import Path
import os
import subprocess
import tempfile

source = Path("main/control.c").read_text()
assert "control_pin.h" not in source
generator = source[source.index("static char boot_pin"):source.index('#include "storage.h"')]
program = """
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
static unsigned i;
static uint32_t esp_random(void) {
    const uint32_t samples[] = {UINT32_MAX,4200000000U,4000000007U,4199999999U};
    assert(i < 4);
    return samples[i++];
}
""" + generator + """
int main(void) {
    ensure_boot_pin();
    assert(i == 3 && !strcmp(boot_pin, "00000007"));
    ensure_boot_pin();
    assert(i == 3 && !strcmp(boot_pin, "00000007"));
    memset(boot_pin, 0, sizeof boot_pin);
    ensure_boot_pin();
    assert(!strcmp(boot_pin, "99999999"));
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "pin"
    subprocess.run([os.getenv("CC", "cc"), "-x", "c", "-", "-o", exe],
                   input=program, text=True, check=True)
    subprocess.run([exe], check=True)
print("PASS boot PIN")
