"""Bounded Linux acquisition with exact child identities and an explicit environment.

The caller supplies a quota and a whole-acquisition deadline. Application-specific
request and cancellation deadlines remain owned by the workload checker.
"""
from pathlib import Path
import json,math,os,re,signal,subprocess,time
ROOT=Path(__file__).resolve().parents[3]

def run_owned(n, command, environment, *, evidence_root, budget_bytes, timeout_seconds,
              accounting_roots=(), working_directory=None):

 if not isinstance(n,str) or re.fullmatch(r'[a-z][a-z0-9-]*',n)is None:raise ValueError('invalid acquisition role')
 if type(budget_bytes)is not int or budget_bytes<=33554432:raise ValueError('evidence quota must exceed retirement reserve')
 if type(timeout_seconds)not in(int,float) or not math.isfinite(timeout_seconds) or timeout_seconds<=0:raise ValueError('positive finite acquisition deadline required')
 if not command or not all(isinstance(v,str)for v in command):raise ValueError('explicit command required')
 evidence_root=Path(evidence_root).resolve(strict=True)
 roots=[evidence_root,*[Path(root).resolve(strict=True)for root in accounting_roots]]
 cwd=Path(working_directory).resolve(strict=True)if working_directory is not None else ROOT
 if not cwd.is_dir()or not all(root.is_dir()for root in roots):raise ValueError('acquisition working and accounting directories required')
 if(evidence_root/('role-'+n+'-container-process.json')).exists():raise ValueError('acquisition role already reserved')
 def write(name,value):
  with(evidence_root/name).open('x')as stream:stream.write(json.dumps(value,indent=2)+'\n')
 # A subreaper retains orphaned checker descendants. pidfds name exact
 # kernel process identities, so no saved numeric PID/PGID is signaled.
 import ctypes
 libc=ctypes.CDLL(None,use_errno=True)
 if libc.prctl(36,1,0,0,0)!=0:raise OSError(ctypes.get_errno(),'subreaper setup failed')
 cmd=list(command);env=dict(environment)
 proc=None
 owned={}
 def row(pid):
  try:
   fields=Path(f'/proc/{pid}/stat').read_text().rsplit(')',1)[1].split()
   return int(fields[1]),int(fields[19])
  except (FileNotFoundError,ProcessLookupError):return None
 def refresh():
  rows={int(p.name):r for p in Path('/proc').iterdir() if p.name.isdigit() and (r:=row(int(p.name))) is not None}
  live={pid for pid,(birth,fd) in owned.items() if pid in rows and rows[pid][1]==birth}
  live.add(os.getpid())
  while True:
   added=False
   for pid,(parent,birth) in rows.items():
    if pid==os.getpid() or pid in live or parent not in live:continue
    try:fd=os.pidfd_open(pid)
    except ProcessLookupError:continue
    if row(pid)!=(parent,birth):os.close(fd);continue
    if pid in owned:os.close(owned[pid][1])
    owned[pid]=(birth,fd);live.add(pid);added=True
   if not added:break
 def send(pid,sig):
  if pid not in owned:return
  try:signal.pidfd_send_signal(owned[pid][1],sig)
  except ProcessLookupError:pass
 def used():
  seen=set();total=0
  for root in roots:
   if not root.exists():continue
   for p in root.rglob('*'):
    if not p.is_file():continue
    try:t=p.stat()
    except FileNotFoundError:continue
    key=(t.st_dev,t.st_ino)
    if key not in seen:total+=t.st_size;seen.add(key)
  return total
 def stop():
  refresh();send(proc.pid,signal.SIGINT);deadline=time.monotonic()+15
  while time.monotonic()<deadline and proc.poll() is None:
   refresh()
   try:proc.wait(timeout=0.25)
   except subprocess.TimeoutExpired:pass
  refresh()
  for pid in owned:send(pid,signal.SIGKILL)
  proc.wait()
  # Descendants created during shutdown are reparented to this subreaper.
  deadline=time.monotonic()+10
  while time.monotonic()<deadline:
   refresh()
   for pid in owned:send(pid,signal.SIGKILL)
   try:
    if os.waitpid(-1,os.WNOHANG)==(0,0):time.sleep(0.05)
   except ChildProcessError:break
  else:raise RuntimeError('owned descendants did not retire within shutdown bound')
 if used()>=budget_bytes-33554432:raise RuntimeError('evidence budget rejected before acquisition launch')
 deadline=time.monotonic()+timeout_seconds
 try:
  proc=subprocess.Popen(cmd,cwd=cwd,start_new_session=True,env=env)
  refresh()
  write(f'role-{n}-container-process.json',{'pid':proc.pid,'command':cmd,'workingDirectory':str(cwd),'accountingRoots':[str(root)for root in roots],'cancellation':'pidfd identities and child subreaper'})
  while proc.poll() is None:
   refresh();size=used()
   if time.monotonic()>deadline:
    stop();raise RuntimeError("bounded prerequisite acquisition timed out")
   if size>=budget_bytes-33554432:
    stop();write(f'role-{n}-budget-stop.json',{'status':'failed-budget-stop','observedBytes':size,'stopThresholdBytes':budget_bytes-33554432,'budgetBytes':budget_bytes,'exitCode':proc.returncode,'checkerReaped':True});raise RuntimeError('live evidence budget stop')
   try:proc.wait(timeout=0.25)
   except subprocess.TimeoutExpired:pass
  if proc.returncode:stop()
  else:
   refresh()
   size=used()
   if size>=budget_bytes-33554432:
    stop();write(f'role-{n}-budget-stop.json',{'status':'failed-budget-stop','observedBytes':size,'stopThresholdBytes':budget_bytes-33554432,'budgetBytes':budget_bytes,'exitCode':proc.returncode,'checkerReaped':True});raise RuntimeError('final evidence budget stop')
   remaining=[pid for pid,(birth,fd) in owned.items() if (now:=row(pid)) is not None and now[1]==birth]
   if remaining:
    stop();raise RuntimeError('acquisition descendants did not retire')
   if time.monotonic()>deadline:
    stop();raise RuntimeError('bounded acquisition timed out before retirement')
   write(f'role-{n}-retirement.json',{'exit':0,'expectedExit':0,'forced':False,'childReaped':True,'processGroupExited':True,'interrupted':None,'retirementError':None})
 except BaseException:
  if proc is not None:stop()
  raise
 finally:
  for birth,fd in owned.values():os.close(fd)
 if proc.returncode:raise SystemExit(proc.returncode)
