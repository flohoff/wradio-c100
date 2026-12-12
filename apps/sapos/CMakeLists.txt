add_executable(wradio-sapos
	wradio-sapos.cpp
	rtcm/rtcmconsumer.cpp
	rtcm/crc24q.c
	output/base64.cpp
	logging/stderrlogger.cpp)
target_include_directories(wradio-sapos PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(wradio-sapos wradio)
set_target_properties(wradio-sapos PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})

include(GNUInstallDirs)
install(TARGETS wradio-sapos RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
