# Run by CPack's "External" generator (see cmake/Packaging.cmake): turns the
# staged install tree into one self-extracting installer,
#
#   <CPACK_PACKAGE_FILE_NAME>.run  =  installer.sh (header)  +  payload.tar.gz
#
# The header finds the line after its "__PAYLOAD_BELOW__" marker and pipes the
# rest of the file into tar.

# The staged tree contains <prefix>/bin/graphing-calculator; find <prefix>.
file(GLOB_RECURSE staged_files LIST_DIRECTORIES false "${CPACK_TOPLEVEL_DIRECTORY}/*")
list(FILTER staged_files INCLUDE REGEX "/bin/graphing-calculator$")
list(LENGTH staged_files count)
if(NOT count EQUAL 1)
    file(GLOB_RECURSE everything RELATIVE "${CPACK_TOPLEVEL_DIRECTORY}" "${CPACK_TOPLEVEL_DIRECTORY}/*")
    message(FATAL_ERROR "Expected one staged bin/graphing-calculator in "
                        "${CPACK_TOPLEVEL_DIRECTORY}, found ${count}. Staged files:\n${everything}")
endif()
set(staged_executables "${staged_files}")
get_filename_component(bin_dir "${staged_executables}" DIRECTORY)
get_filename_component(stage_root "${bin_dir}" DIRECTORY)

set(work_dir "${CPACK_TEMPORARY_DIRECTORY}/../run-installer")
file(REMOVE_RECURSE "${work_dir}")
file(MAKE_DIRECTORY "${work_dir}")

# Payload: bin/ and share/ relative to the prefix, owned by root inside the archive.
set(payload "${work_dir}/payload.tar.gz")
execute_process(
    COMMAND tar --owner=0 --group=0 -czf "${payload}" bin share
    WORKING_DIRECTORY "${stage_root}"
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Creating the installer payload failed")
endif()

# Header with the version filled in.
set(GC_VERSION "${CPACK_PACKAGE_VERSION}")
set(GC_ARCH "${CPACK_GC_ARCH}")
set(header "${work_dir}/installer.sh")
configure_file("${CPACK_GC_INSTALLER_TEMPLATE}" "${header}" @ONLY NEWLINE_STYLE UNIX)

set(installer "${work_dir}/${CPACK_PACKAGE_FILE_NAME}.run")
execute_process(
    COMMAND sh -c "cat \"$0\" \"$1\" > \"$2\"" "${header}" "${payload}" "${installer}"
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Assembling the installer failed")
endif()
file(CHMOD "${installer}" PERMISSIONS
     OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)

# CPack copies the files listed here into the package directory.
set(CPACK_EXTERNAL_BUILT_PACKAGES "${installer}")
