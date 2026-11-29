# ============================================================================
#  GLFW-Patch: DirectInput-Ausfall darf den Start nicht verhindern
#
#  GLFW initialisiert Gamepads ueber DirectInput. Schlaegt DirectInput8Create
#  fehl (z.B. wenn die DirectInput-Registrierung der Windows-Installation
#  beschaedigt ist), speichert GLFW einen Fehler (GLFW_PLATFORM_ERROR).
#
#  raylib prueft nach dem Aufbau des OpenGL-Kontexts mit glfwGetError(), ob
#  dieser Schritt geklappt hat - und deutet den gespeicherten DirectInput-Fehler
#  als "Grafik-Device kaputt". InitWindow() bricht dann ab, baut aber noch die
#  Render-Pipeline auf, was ohne Kontext zu einem Absturz fuehrt: Die EXE zeigt
#  kurz ein Fenster und verschwindet.
#
#  Das Spiel nutzt keine Gamepads. Der Patch laesst GLFW deshalb ohne
#  DirectInput weitermachen: keine Gamepads, aber ein funktionierendes Fenster.
#
#  Wird bei jedem Configure-Lauf auf den heruntergeladenen raylib-Quelltext
#  angewendet und ist idempotent (Marker STATION7_NO_DINPUT).
# ============================================================================
if(NOT DEFINED GLFW_SOURCE_DIR)
    message(FATAL_ERROR "GLFW-Patch: GLFW_SOURCE_DIR ist nicht gesetzt")
endif()

set(_file "${GLFW_SOURCE_DIR}/src/external/glfw/src/win32_joystick.c")
if(NOT EXISTS "${_file}")
    message(WARNING "GLFW-Patch: ${_file} nicht gefunden - nichts zu patchen")
    return()
endif()

file(READ "${_file}" _src)
if(_src MATCHES "STATION7_NO_DINPUT")
    return() # bereits gepatcht
endif()

set(_old "            _glfwInputError(GLFW_PLATFORM_ERROR,\n                            \"Win32: Failed to create interface\");\n            return GLFW_FALSE;")
set(_new "            // STATION7_NO_DINPUT: ohne DirectInput gibt es nur keine Gamepads.\n            _glfw.win32.dinput8.api = NULL;\n            return GLFW_TRUE;")

string(FIND "${_src}" "${_old}" _pos)
if(_pos EQUAL -1)
    message(WARNING "GLFW-Patch: erwartete Stelle nicht gefunden (GLFW-Version geaendert?)")
    return()
endif()

string(REPLACE "${_old}" "${_new}" _patched "${_src}")
file(WRITE "${_file}" "${_patched}")
message(STATUS "GLFW-Patch: DirectInput-Ausfall ist jetzt nicht mehr fatal")
