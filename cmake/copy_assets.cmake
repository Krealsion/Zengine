# Puts a game's files beside the game that is handed out, when that is built. Run by zen_add_game's
# <name>-ship-assets, with FROM and TO, and MAY_BE_MISSING for a folder nobody named: a game may have
# no files, or get its first ones after it was configured.
if(MAY_BE_MISSING AND NOT IS_DIRECTORY "${FROM}")
  return()
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_directory "${FROM}" "${TO}" COMMAND_ERROR_IS_FATAL ANY)
