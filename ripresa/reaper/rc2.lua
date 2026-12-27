dofile(CMD_DIR.."rend_lib.lua") dofile(CMD_DIR.."par.lua")
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.InsertTrackAtIndex(0,false) local a=reaper.GetTrack(0,0)
local it=reaper.AddMediaItemToTrack(a) local tk=reaper.AddTakeToMediaItem(it)
reaper.SetMediaItemTake_Source(tk,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/user_clip.wav")) reaper.SetMediaItemInfo_Value(it,"D_LENGTH",7)
reaper.TrackFX_AddByName(a,"VST3:Officina Rig Chain",false,-1) local m=P(a) local o=io.open(CMD_DIR.."rc.txt","w") local T=64
local function sh(i) local _,t=reaper.TrackFX_GetFormattedParamValue(a,0,m[i],"") return t end
S(a,m,"Pre 1 Type",1/T) o:write("type 1/65: ",sh("Pre 1 Type"),"\n") S(a,m,"Pre 1 Type",0) render("rc_empty")
local function go(n,ty,k) S(a,m,"Pre 1 Type",ty/T) for i,v in pairs(k) do S(a,m,"Pre 1 Knob "..i,v) end render("rc_"..n) o:write(n," ",sh("Pre 1 Type"),"\n") for i,v in pairs(k) do o:write("   k",i,"=",sh("Pre 1 Knob "..i)) end o:write("\n") end
for t=0,5 do go("treble"..t,26,{.4,.5,.5,t/5}) end
local d={.4,0,.7,.704,.3,1,.2,0,.15,.212,.3,.475,.02,.84,0,2/7,0,0,0,0,0} go("synmono",43,d) d[20]=1 go("synpoly",43,d) for i=0,reaper.TrackFX_GetNumParams(a,0)-1 do local _,n=reaper.TrackFX_GetParamName(a,0,i,"") if n:match("^Pre 1 ") then o:write(n,"=",sh(n)," ; ") end end o:close()
