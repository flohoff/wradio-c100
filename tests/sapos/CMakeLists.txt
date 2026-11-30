set(SAPOS ${PROJECT_SOURCE_DIR}/apps/sapos)

add_executable(rtcm_test rtcm_test.cpp ${SAPOS}/rtcm/crc24q.c)
target_include_directories(rtcm_test PRIVATE
	${PROJECT_SOURCE_DIR}/tests
	${SAPOS})
target_link_libraries(rtcm_test wradio)
add_test(NAME rtcm COMMAND rtcm_test)

add_executable(stderrlogger_test stderrlogger_test.cpp
	${SAPOS}/logging/stderrlogger.cpp)
target_include_directories(stderrlogger_test PRIVATE
	${PROJECT_SOURCE_DIR}/tests
	${SAPOS})
target_link_libraries(stderrlogger_test wradio)
add_test(NAME stderrlogger COMMAND stderrlogger_test)
