-- smoke_flush: smoke del flush() en REAPER con el transporte PARADO (14-dic).
-- USO: Actions -> "ReaScript: Run ReaScript (EEL2 or Lua)..." -> este fichero
-- (NO "Run last": cachea el contenido de la última carga, no relee el disco).
-- EVIDENCIA REAL: tras ejecutar, Ctrl+S en REAPER y mirar el <STATE> del `.rpp`
-- (lo graba el propio plugin desde su motor): debe decir "DML-1176 11 8 ...".
-- OJO semántica: la lectura inmediata por TrackFX_GetParamNormalized devuelve el
-- caché del host (0.5) porque REAPER entrega los eventos por flush() en idle/save,
-- no sincrónico. Cerrar y reabrir la GUI (pestañas Param/UI) debe mostrar INPUT=8.
-- APIs correctas (doc REAPER 7.86): TrackFX_GetParamNormalized / TrackFX_SetParamNormalized
local t = reaper.GetSelectedTrack(0, 0) or reaper.GetTrack(0, 0)
local f = io.open("/tmp/smoke1176_v2.txt", "w")
local fx = 0
local a = reaper.TrackFX_GetParamNormalized(t, fx, 0)
f:write("INPUT_antes_norm=" .. string.format("%.3f", a) .. "\n"); f:flush()
local okset = reaper.TrackFX_SetParamNormalized(t, fx, 0, 0.8)
f:write("set_norm_0.8 ok=" .. tostring(okset) .. "\n"); f:flush()
local b = reaper.TrackFX_GetParamNormalized(t, fx, 0)
f:write("INPUT_despues_norm=" .. string.format("%.3f", b) .. "\n"); f:flush()
if reaper.TrackFX_GetFormattedParamValue then
  local okf, res = pcall(function()
    local okt, txt = reaper.TrackFX_GetFormattedParamValue(t, fx, 0, "")
    return tostring(txt)
  end)
  f:write("INPUT_txt=" .. tostring(okf and res or ("ERR:" .. tostring(res))) .. "\n")
else
  f:write("INPUT_txt=(GetFormattedParamValue no existe en este build)\n")
end
f:close()
