set(SAPOS ${PROJECT_SOURCE_DIR}/apps/sapos)

add_executable(rtcm_test rtcm_test.cpp ${SAPOS}/rtcm/crc24q.c)
target_include_directories(rtcm_test PRIVATE
	${PROJECT_SOURCE_DIR}/tests
	${SAPOS}
	${PROJECT_SOURCE_DIR}/lib)
add_test(NAME rtcm COMMAND rtcm_test)
