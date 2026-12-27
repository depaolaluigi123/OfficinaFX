local out=io.open(CMD_DIR.."dump_"..CMD_KEY..".txt","w")
reaper.InsertTrackAtIndex(0,false); local tr=reaper.GetTrack(0,0)
local nm=CMD_NAME:gsub("^VST3?: ",""); local fx=reaper.TrackFX_AddByName(tr,nm,false,-1)
if fx<0 then out:write("NOTFOUND\n") else
 local n=reaper.TrackFX_GetNumParams(tr,fx); local _,np=reaper.TrackFX_GetPresetIndex(tr,fx)
 out:write("params "..n.." presets "..tostring(np).."\n")
 for p=0,math.min(n-1,600) do local _,pn=reaper.TrackFX_GetParamName(tr,fx,p,""); local _,v=reaper.TrackFX_GetFormattedParamValue(tr,fx,p,"")
  out:write(p.."|"..pn.."|"..string.format("%.3f",reaper.TrackFX_GetParamNormalized(tr,fx,p)).."|"..v.."\n") end end
out:close()
