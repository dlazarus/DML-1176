cmake_minimum_required(VERSION 3.16)
project(dml1176clap CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Placa de fondo del mockup congelado: se incrusta en el binario como array C
# (build/plate_png.h). Regenerar el PNG: tools/export_plate.sh.
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/plate_png.h
  COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed.py
          ${CMAKE_CURRENT_SOURCE_DIR}/src/assets/plate.png
          ${CMAKE_CURRENT_BINARY_DIR}/plate_png.h g_plate_png
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/assets/plate.png
          ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed.py
  COMMENT "incrustando placa plate.png")
add_custom_target(plate_hdr DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/plate_png.h)

add_library(dml1176 SHARED
  src/plugin.cpp
  src/gui.cpp
)
add_dependencies(dml1176 plate_hdr)
target_include_directories(dml1176 PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include
  ${CMAKE_CURRENT_BINARY_DIR}
)
set_target_properties(dml1176 PROPERTIES
  PREFIX ""
  OUTPUT_NAME "DML-1176"   # 15-dic: artefacto con el nombre del repo (build/DML-1176.clap)
  SUFFIX ".clap"
  C_VISIBILITY_PRESET hidden
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
)
target_compile_options(dml1176 PRIVATE -O2 -fPIC)
target_link_libraries(dml1176 PRIVATE X11 cairo m pthread dl)

# Mini-host de pruebas (dlopen + proceso + render PNG de la GUI)
add_executable(clap_host_test test/host.cpp)
target_include_directories(clap_host_test PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include
)
target_compile_features(clap_host_test PRIVATE cxx_std_17)
target_link_libraries(clap_host_test PRIVATE dl m pthread)

# Bateria del modelo DSP (sin CLAP): src/dsp.h puro
add_executable(dsp_test test/dsp_test.cpp)
target_include_directories(dsp_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(dsp_test PRIVATE cxx_std_17)
target_link_libraries(dsp_test PRIVATE m)

# --- probes (paso 14): tablas de respuesta/tiempos/clics/WAVs. Son sondas
# con invariantes: build.sh los ejecuta y su ultima linea es RESULTADO ---
foreach(probe probe_response probe_times probe_clicks probe_wav probe_meter probe_levels)
  add_executable(${probe} test/${probe}.cpp)
  target_include_directories(${probe} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_compile_features(${probe} PRIVATE cxx_std_17)
  target_link_libraries(${probe} PRIVATE m)
endforeach()

# make install-clap  -> copia a ~/.clap
add_custom_target(install-clap
  COMMAND ${CMAKE_COMMAND} -E make_directory $ENV{HOME}/.clap
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          $<TARGET_FILE:dml1176> $ENV{HOME}/.clap/DML-1176.clap
  DEPENDS dml1176
)
