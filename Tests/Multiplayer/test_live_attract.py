"""Exercise opt-in discovery, relay admission and live replay decoding offline."""
import argparse
import json
from pathlib import Path
import subprocess
from test_build_compatibility import find_compiler

here = Path(__file__).resolve().parent
scripts = here.parents[1] / "Assets/Scripts/Multiplayer"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--report-dir", type=Path, required=True)
out = parser.parse_args().report_dir.resolve()
out.mkdir(parents=True, exist_ok=True)
driver = out / "LiveAttractDriver.exe"
sources = [scripts / (name + ".cs") for name in (
    "Idas3EosP2P", "Idas3EosPackets", "Idas3OnlineUsername", "Idas3LiveStream", "Idas3LiveLink")]
sources += [here / "EosStatsP2PFakes.cs", here / "LiveAttractDriver.cs"]
subprocess.run([find_compiler(None), "/nologo", "/warnaserror+", "/unsafe", "/target:exe",
                "/out:" + str(driver), *sources], check=True)
run = subprocess.run([driver], text=True, capture_output=True, timeout=30)
checks = run.stdout.splitlines()
(out / "report.json").write_text(json.dumps(dict(passed=run.returncode == 0, scope=__doc__,
                                                  checks=checks, error=run.stderr), indent=2))
if run.returncode:
    raise RuntimeError(run.stderr)
print(f"PASS {len(checks)} checks")
