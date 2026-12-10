"""AI-generated local experimental reference, not a Wine contribution.
Private dummy-Xorg + fresh-prefix display metadata test. No app/UI automation.
"""
from pathlib import Path
import argparse, hashlib, json, os, queue, re, secrets, shutil, subprocess, threading, time

ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument('--runtime', required=True, help='Installed, isolated Wine runtime with bin/wine and bin/wineserver')
parser.add_argument('--dummy-module-dir', required=True, help='Xorg module directory containing ONLY drivers/dummy_drv.so')
parser.add_argument('--xorg', default='/usr/lib/xorg/Xorg', help='Actual Xorg server binary, not a privileged wrapper')
parser.add_argument('--label', default='original')
args = parser.parse_args()
runtime = Path(args.runtime).resolve()
module_dir = Path(args.dummy_module_dir).resolve()
xorg = Path(args.xorg).resolve()
if not re.fullmatch(r'[A-Za-z0-9_-]+', args.label):
    parser.error('--label must contain only letters, numbers, underscore or hyphen')
if not (module_dir/'drivers/dummy_drv.so').is_file():
    parser.error('Missing drivers/dummy_drv.so in private module directory')
if list((module_dir/'drivers').glob('*_drv.so')) != [module_dir/'drivers/dummy_drv.so']:
    parser.error('Use a private module directory containing only the dummy driver')
for executable in [runtime/'bin/wine', runtime/'bin/wineserver', xorg]:
    if not executable.is_file(): parser.error('Missing executable: '+str(executable))
for probe_file in ['persistent-display-probe.exe', 'monitor-probe.exe']:
    if not (ROOT/probe_file).is_file(): parser.error('Build the probes first: '+probe_file)
(ROOT/'xorg.conf.d').mkdir(exist_ok=True)
run = ROOT / ('run-' + args.label + '-' + str(time.time_ns()))
run.mkdir()
prefix = run/'prefix'
prefix.mkdir()
assert prefix.is_relative_to(ROOT)
display_id = next(n for n in range(180, 220) if not Path('/tmp/.X11-unix/X'+str(n)).exists() and not Path('/tmp/.X'+str(n)+'-lock').exists())
display = ':' + str(display_id)
auth = run/'Xauthority'
auth.touch(mode=0o600)
subprocess.run(['xauth', '-f', str(auth), 'add', display, 'MIT-MAGIC-COOKIE-1', secrets.token_hex(16)], check=True)
env = dict(os.environ, DISPLAY=display, XAUTHORITY=str(auth), WINEPREFIX=str(prefix),
           WINELOADER=str(runtime/'bin/wine'), WINESERVER=str(runtime/'bin/wineserver'), WINEARCH='win64',
           WINEDLLOVERRIDES='winemenubuilder.exe=d;mscoree,mshtml=d',
           WINEDEBUG='-all,trace+display,trace+xrandr,trace+sysparams', WINE_DISPLAY_REFRESH_TEST='private-headless-only',
           XDG_CACHE_HOME=str(run/'cache'))
for key in ['WAYLAND_DISPLAY', 'LD_PRELOAD', 'WINEDLLPATH', '__COMPAT_LAYER']:
    env.pop(key, None)
serverlog=(run/'xorg-stdout.log').open('w')
server=subprocess.Popen([str(xorg),display,'-config',str(ROOT/'xorg-multi.conf'),
    '-configdir',str(ROOT/'xorg.conf.d'),'-modulepath',str(module_dir),
    '-logfile',str(run/'xorg.log'),'-auth',str(auth),'-nolisten','tcp','-noreset','-novtswitch','-sharevts'],
    env=env,stdout=serverlog,stderr=subprocess.STDOUT)
probe=None
probeerr=None
snapshots=[]
summary={'run':str(run),'runtime':str(runtime),'prefix':str(prefix),'display':display,'steps':snapshots}

def xrandr(*arguments):
    return subprocess.run(['xrandr',*arguments],env=env,capture_output=True,text=True,check=True).stdout

def host(label):
    raw=xrandr('--query'); (run/(label+'-host.txt')).write_text(raw)
    monitors=[]
    for line in raw.splitlines():
        m=re.match(r'(\S+) connected (primary )?(\d+)x(\d+)\+(\d+)\+(\d+)',line)
        if m:monitors.append({'output':m[1],'primary':bool(m[2]),'width':int(m[3]),'height':int(m[4]),'x':int(m[5]),'y':int(m[6])})
    primary=next(x for x in monitors if x['primary'])
    return sorted([(m['x']-primary['x'],m['y']-primary['y'],m['x']-primary['x']+m['width'],m['y']-primary['y']+m['height'],int(m['primary'])) for m in monitors])

def parsed(raw):
    return sorted(set(tuple(map(int,(m[1],m[2],m[3],m[4],m[0]))) for m in re.findall(r'monitor=\S+ primary=(\d+) bounds=(-?\d+),(-?\d+),(-?\d+),(-?\d+) work=',raw)))

def checkpoint(label,raw):
    (run/(label+'.txt')).write_text(raw)
    expected=host(label); observed=parsed(raw)
    row={'step':label,'expected':expected,'observed':observed,'matches_host':expected==observed}
    snapshots.append(row); print(json.dumps(row),flush=True)

def fresh(label):
    with (run/(label+'-stderr.log')).open('w') as err:
        r=subprocess.run([str(runtime/'bin/wine'),str(ROOT/'monitor-probe.exe')],env=env,text=True,stdout=subprocess.PIPE,stderr=err,timeout=60)
    if r.returncode:raise RuntimeError(label+' failed '+str(r.returncode))
    checkpoint(label,r.stdout)

try:
    for _ in range(50):
        if server.poll() is not None:raise RuntimeError('isolated Xorg exited')
        if subprocess.run(['xdpyinfo'],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode==0:break
        time.sleep(.1)
    else:raise RuntimeError('isolated Xorg not ready')
    for mode in ['1920x1080','1280x720']:xrandr('--addmode','DUMMY1',mode)
    xrandr('--output','DUMMY0','--mode','1920x1080','--pos','0x0','--primary',
           '--output','DUMMY1','--mode','1280x720','--pos','1920x0')
    probeerr=(run/'persistent-stderr.log').open('w')
    probe=subprocess.Popen([str(runtime/'bin/wine'),str(ROOT/'persistent-display-probe.exe'),'--isolated-display-refresh-test'],
        env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=probeerr,text=True,bufsize=1)
    lines=queue.Queue()
    def reader():
        for line in probe.stdout:lines.put(line)
        lines.put(None)
    threading.Thread(target=reader,daemon=True).start()
    def response(marker,timeout=60):
        collected=[]; deadline=time.monotonic()+timeout
        while True:
            line=lines.get(timeout=max(.01,deadline-time.monotonic()))
            if line is None:raise RuntimeError('persistent probe exited before '+marker)
            collected.append(line)
            if line.strip()==marker:return ''.join(collected)
    def command(label,value):
        probe.stdin.write(value+'\n');probe.stdin.flush();checkpoint(label,response('DONE'))
    checkpoint('01-initial-A',response('READY'))
    command('02-prime-A','REFRESH')
    # No new Wine prefix or server between these monitor transitions.
    xrandr('--output','DUMMY0','--pos','0x720','--output','DUMMY1','--pos','1920x0')
    time.sleep(1)
    fresh('03-relocated-B')
    command('04-relocated-A-before-refresh','SNAPSHOT')
    command('05-relocated-A-refresh','REFRESH')
    fresh('06-relocated-B-after-A')
    xrandr('--output','DUMMY1','--primary')
    time.sleep(1)
    fresh('07-primary-B')
    command('08-primary-A-refresh','REFRESH')
    fresh('09-primary-B-after-A')
    xrandr('--output','DUMMY1','--mode','1920x1080','--pos','1920x0')
    time.sleep(1)
    fresh('10-resized-B')
    command('11-resized-A-refresh','REFRESH')
    fresh('12-resized-B-after-A')
    command('13-stable-A-refresh','REFRESH')
    fresh('14-stable-B-after-A')
    xrandr('--output','DUMMY0','--primary','--pos','0x0','--output','DUMMY1','--off')
    time.sleep(1)
    fresh('15-disconnected-B')
    command('16-disconnected-A-refresh','REFRESH')
    fresh('17-disconnected-B-after-A')
    xrandr('--output','DUMMY1','--mode','1280x720','--pos','1920x0','--primary')
    time.sleep(1)
    fresh('18-reconnected-B')
    command('19-reconnected-A-refresh','REFRESH')
    fresh('20-reconnected-B-after-A')
    command('21-reconnected-stable-A-refresh','REFRESH')
    fresh('22-reconnected-stable-B-after-A')
    maps=Path('/proc/'+str(probe.pid)+'/maps').read_text()
    paths=sorted(set(line.split()[-1] for line in maps.splitlines() if 'winex11.so' in line or 'win32u.so' in line))
    summary['mapped_modules']=[{'path':p,'sha256':hashlib.sha256(Path(p).read_bytes()).hexdigest()} for p in paths]
    probe.stdin.write('QUIT\n');probe.stdin.flush();probe.wait(timeout=10)
    summary['probe_exit']=probe.returncode
except Exception as exc:
    summary['exception']=type(exc).__name__+': '+str(exc)
    print(summary['exception'],flush=True)
finally:
    if probe and probe.poll() is None:
        probe.terminate()
        try:probe.wait(timeout=5)
        except subprocess.TimeoutExpired:pass
    # This environment identifies only this fresh test prefix/server.
    assert Path(env['WINEPREFIX']).is_relative_to(ROOT) and str(prefix)==env['WINEPREFIX']
    subprocess.run([str(runtime/'bin/wineserver'),'-k'],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=10)
    subprocess.run([str(runtime/'bin/wineserver'),'-w'],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=10)
    if probeerr:probeerr.close()
    if server.poll() is None:server.terminate();server.wait(timeout=10)
    serverlog.close()
    summary['mismatch_count']=sum(not x['matches_host'] for x in snapshots)
    summary['post_prime_checks']=len([x for x in snapshots if x['step']!='01-initial-A'])
    summary['post_prime_mismatches']=sum(not x['matches_host'] for x in snapshots if x['step']!='01-initial-A')
    (run/'result.json').write_text(json.dumps(summary,indent=2)+'\n')
    print('RESULT',str(run/'result.json'),'mismatches',summary['mismatch_count'],flush=True)

# Baseline mismatches intentionally yield failure; initialization is reported separately.
raise SystemExit(1 if summary.get("exception") or summary["post_prime_mismatches"] else 0)
