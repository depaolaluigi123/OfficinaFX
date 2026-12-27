function P(tr) local m={} for i=0,reaper.TrackFX_GetNumParams(tr,0)-1 do local _,n=reaper.TrackFX_GetParamName(tr,0,i,"") m[n]=i end return m end
function S(tr,m,n,v) assert(m[n],"no "..n); reaper.TrackFX_SetParamNormalized(tr,0,m[n],v) end
function clr(tr,m) for _,s in ipairs{"Pre ","Loop "} do for i=1,8 do S(tr,m,s..i.." Type",0) S(tr,m,s..i.." On",1) for k=1,6 do S(tr,m,s..i.." Knob "..k,.5) end end end end
