"""Read the last local sessions and up to six Apple reports for Wishes on XD."""
from pathlib import Path
import datetime, json, os, re, subprocess, tempfile
os.umask(0o077)
root = Path(__file__).resolve().parent
device = os.environ['DEVICE_ID']
bundle = os.environ['PRODUCT_BUNDLE_IDENTIFIER']
evidence = root/'evidence'/'diagnostics'
evidence.mkdir(exist_ok=True, parents=True)
out = Path(tempfile.mkdtemp(prefix=datetime.datetime.now().strftime('%Y%m%d-%H%M%S-'), dir=evidence))
print(out, flush=True)

def dev(*args, result=False):
    cmd = ['xcrun','devicectl','device',*args,'--device',device,'--timeout','60']
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder)/'result.json'
        if result:
            cmd += ['--json-output',path]
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=80)
        if r.returncode:
            raise RuntimeError(r.stderr.replace(device,'XD')[:260])
        return json.loads(path.read_bytes())['result'] if result else r.stdout

details = dev('info','details',result=True)
if details['hardwareProperties']['udid'] != device or details['connectionProperties']['pairingState'] != 'paired':
    raise SystemExit('Could not verify paired XD')
app, = dev('info','apps','--bundle-id',bundle,result=True)['apps']
if app['bundleIdentifier'] != bundle:
    raise SystemExit('Unexpected app')
summary = [f"XD Wishes {app['version']} build {app['bundleVersion']} iOS {details['deviceProperties']['osVersionNumber']}"]
for file in ('Diagnostics','startup.txt'):
    try:
        dev('copy','from','--domain-type','appDataContainer','--domain-identifier',bundle,
            '--source','Documents/'+file,'--destination',out/file)
    except RuntimeError as exc:
        summary.append(f'{file} unavailable {exc}')
for p in sorted((out/'Diagnostics').glob('*.log')):
    lines=p.read_text(errors='replace').splitlines()
    summary.append(f'{p.name} {len(lines)} records, last ' + (lines[-1] if lines else 'empty'))
for executable in (root/'Wishes.app/Wishes', root/'evidence/crash-1228/Wishes.app/Wishes'):
    if executable.is_file():
        uuid=subprocess.check_output(['xcrun','dwarfdump','--uuid',executable],text=True).split()[1]
        summary.append(f'{executable.relative_to(root)} UUID {uuid}')
# Retired/ reports are missing from some filtered CoreDevice JSON listings.
listing = dev('info','files','--domain-type','systemCrashLogs')
names = re.findall(r'^\s*((?:Retired/)?Wishes-[0-9-]+(?:\.\d+)?\.ips)\s', listing,re.M)
for name in sorted(set(names),key=lambda p:Path(p).name,reverse=True)[:6]:
    path = out/Path(name).name
    try:
        if not path.exists():
            dev('copy','from','--domain-type','systemCrashLogs','--source',name,'--destination',path)
        report=json.loads(path.read_text().split('\n',1)[1])
        image=next(i for i in report['usedImages'] if i.get('name')=='Wishes')
        summary.append(f"{path.name} build {report['bundleInfo']['CFBundleVersion']} UUID {image['uuid']} "
                       f"{report.get('exception',{}).get('signal','')} {report.get('termination',{}).get('namespace','')}")
        for f in report['threads'][report['faultingThread']]['frames'][:12]:
            if report['usedImages'][f['imageIndex']] is image:
                summary.append(f"  +{f['imageOffset']:x} {f.get('symbol','?')} +{f.get('symbolLocation','?')}")
    except (RuntimeError,ValueError,KeyError,IndexError,StopIteration) as exc:
        summary.append(f'{name} unavailable or unsupported {exc}')
(out/'summary.txt').write_text('\n'.join(summary)+'\n')
print(summary[0],len(list(out.glob('*.ips'))),'reports. See summary.txt')
if not (out/'Diagnostics/current.log').is_file():
    raise SystemExit('No current trace. Check XD connectivity and launch build 9 or later.')
