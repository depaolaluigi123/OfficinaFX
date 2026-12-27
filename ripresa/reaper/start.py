# starts a second, separate Reaper that runs the scripts given by go.sh. Your own Reaper settings are only read.
# PATHS TO CHECK (or set the environment variables of the same name):
#   REAPER_EXE  the program                     Linux e.g. /opt/REAPER/reaper
#   REAPER_CFG  the folder that has reaper.ini  Linux ~/.config/REAPER ; Windows %APPDATA%\REAPER or the portable folder
#   OFX_VST     folder with the VST3 to try, only these are loaded (default: work/vst)
import re,os,shutil,subprocess,time,sys
S=os.path.dirname(os.path.abspath(__file__)); W=os.path.join(S,'work'); WIN=os.name=='nt'
EXE=os.environ.get('REAPER_EXE') or (r'C:\Program Files\REAPER (x64)\reaper.exe' if WIN else '/opt/REAPER/reaper')
CFG=os.environ.get('REAPER_CFG') or (os.path.join(os.environ['APPDATA'],'REAPER') if WIN else os.path.expanduser('~/.config/REAPER'))
VST=os.path.abspath(os.environ.get('OFX_VST') or os.path.join(W,'vst'))
NAME='Officina Rig Chain'; K='ofx'
BODY="""local D=[[%s/]] ; local K="%s"; local NAME="%s"
local function tick()
  local p=D.."cmd_"..K..".lua"; local f=io.open(p,"r")
  if f then f:close(); os.remove(D.."run_"..K..".lua"); os.rename(p,D.."run_"..K..".lua")
    CMD_NAME,CMD_KEY,CMD_DIR=NAME,K,D
    local ok,e=pcall(dofile,D.."run_"..K..".lua"); local o=io.open(D.."done_"..K..".txt","w"); o:write(tostring(ok).." "..tostring(e)); o:close() end
  reaper.defer(tick)
end
tick()
"""
d=os.path.join(W,'cfg'); [os.makedirs(os.path.join(*x),exist_ok=True) for x in ((d,'Scripts'),(d,'Effects'),(W,'out'),(VST,))]
for f in ('reaper.ini','reaper-license.rk','reaper-install.ini'): # stays in work/, which git ignores
    if os.path.exists(os.path.join(CFG,f)): shutil.copy(os.path.join(CFG,f),d)
ini=os.path.join(d,'reaper.ini'); t=open(ini,errors='replace').read() if os.path.exists(ini) else '[REAPER]\n'
if not re.search(r'(?m)^vstpath\w*=',t): t=t.replace('[REAPER]','[REAPER]\n'+('vstpath64=' if WIN else 'vstpath='),1) if '[REAPER]' in t else t
t=re.sub(r'(?m)^(vstpath\w*)=.*$',lambda m:m[1]+'='+VST,t); open(ini,'w',errors='replace').write(t)
open(os.path.join(d,'Scripts','__startup.lua'),'w').write(BODY%(W.replace(os.sep,'/'),K,NAME))
shutil.copy(os.path.join(S,'mclick'),os.path.join(d,'Effects'))
for f in os.listdir(S):
    if f.endswith('.lua'): shutil.copy(os.path.join(S,f),W)
for f in ('done_ofx.txt','dump_ofx.txt'):
    if os.path.exists(os.path.join(W,f)): os.remove(os.path.join(W,f))
shutil.copy(os.path.join(S,'dump_body.lua'),os.path.join(W,'cmd_ofx.lua'))
kw=dict(creationflags=0x8|0x200) if WIN else dict(start_new_session=True)
p=subprocess.Popen([EXE,'-newinst','-new','-nosplash','-cfgfile',ini],close_fds=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,**kw); print('pid',p.pid)
t=time.time()
while time.time()-t<45 and not os.path.exists(os.path.join(W,'done_ofx.txt')): time.sleep(.5)
f=os.path.join(W,'dump_ofx.txt'); print(open(f,errors='replace').readline().strip() if os.path.exists(f) else 'no answer: check the paths above')
