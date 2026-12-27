function setup()
  local tr=reaper.GetTrack(0,0)
  if reaper.CountTrackMediaItems(tr)==0 then
    reaper.GetSetProjectInfo(0,"PROJECT_SRATE",48000,true); reaper.GetSetProjectInfo(0,"PROJECT_SRATE_USE",1,true)
    local it=reaper.AddMediaItemToTrack(tr); local tk=reaper.AddTakeToMediaItem(it)
    local s=reaper.PCM_Source_CreateFromFile(CMD_DIR.."di.wav"); reaper.SetMediaItemTake_Source(tk,s); reaper.SetMediaItemInfo_Value(it,"D_LENGTH",27)
  end
  return tr
end
function render(name)
  reaper.GetSetProjectInfo_String(0,"RENDER_FILE",CMD_DIR.."out",true); reaper.GetSetProjectInfo_String(0,"RENDER_PATTERN",name,true)
  reaper.GetSetProjectInfo_String(0,"RENDER_FORMAT","ZXZhdxgAAA==",true)
  for k,v in pairs{RENDER_SETTINGS=0,RENDER_BOUNDSFLAG=1,RENDER_CHANNELS=2,RENDER_SRATE=48000,RENDER_TAILFLAG=0,RENDER_ADDTOPROJ=0,RENDER_DITHER=0} do reaper.GetSetProjectInfo(0,k,v,true) end
  os.remove(CMD_DIR.."out/"..name..".wav"); reaper.Main_OnCommand(42230,0)
end
