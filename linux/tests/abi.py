import os,shlex,json,subprocess
from pathlib import Path
src=Path('out/tests/abi.cpp').resolve()
cmd=next(x for x in json.load(open('out/build/proton/compile_commands.json')) if x["file"].endswith('/PerformanceProductExtension.cpp'))
args=shlex.split(cmd['command'])
args=args[:args.index('-o')]
args += ['-fsyntax-only','-Wno-invalid-offsetof','-ferror-limit=0',str(src)]
r=subprocess.run(args,cwd=cmd['directory'],capture_output=True, text=True)
Path('out/tests/abi.log').write_text(r.stdout+r.stderr)
if r.returncode: print((r.stdout+r.stderr)[:2000])
else: print("OK",src.read_text().count("static_assert"),"Win64 ABI and SDK checks")
raise SystemExit(r.returncode)
