add_subdirectory(lib)
add_subdirectory(sapos)

find_program(PERL perl)
if(PERL)
	add_test(NAME no_console_output
		COMMAND ${PERL} ${CMAKE_CURRENT_SOURCE_DIR}/check_console.pl
			${PROJECT_SOURCE_DIR}/lib)
endif()
