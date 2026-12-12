option(AV2OBU_SMALL_FOOTPRINT "small footprint build" OFF)

if(AV2OBU_SMALL_FOOTPRINT)
  message(STATUS "tools: small footprint selected")
  add_compile_definitions(SMALL_FOOTPRINT)
else()
  message(STATUS "tools: normal footprint selected")
  add_compile_definitions(FDUMP_DEFINE)
  add_compile_definitions(FPRINT_ERRORS)
endif()

add_executable(av2obu-bin av2obu.cc)
target_include_directories(av2obu-bin PUBLIC ../src)
target_link_libraries(av2obu-bin PUBLIC av2obu)
# rename executable using target properties
set_target_properties(av2obu-bin PROPERTIES OUTPUT_NAME av2obu)

# getopt port needed on windows
if(WIN32)
  target_include_directories(av2obu-bin PRIVATE ../ya_getopt)
  target_sources(av2obu-bin PRIVATE ../ya_getopt/ya_getopt.c)
endif()
