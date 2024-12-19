# THE LIST OF PLUGINS AND THE CORRESPONDING SOURCE FILES
# ======================================================
set(
  BALL_LAURUS_PLUGINS
  SimplePass
  PGOCounterProfiler
  PGOCounterArray
  PGOProfileReader
  PGOBallLaurusProfiler
  HotPathSSA
)

set(SimplePass_SOURCES
  SimplePass.cpp)
set(PGOCounterArray_SOURCES
  PGOCounterArray.cpp)
set(HotPathSSA_SOURCES
  InstrumentHPSSA.cpp)
set(PGOCounterProfiler_SOURCES
  PGOCounterProfiler.cpp)
set(PGOProfileReader_SOURCES
  PGOProfileReader.cpp)
set(PGOBackEdgeCase_SOURCES
  PGOBackEdgeCase.cpp)
set(PGOBallLaurusInitialisation_SOURCES
  PGOBallLaurusInitialisation.cpp)
set(PGOBallLaurusProfiler_SOURCES
  BallLaurusProfiler.cpp)

# CONFIGURE THE PLUGIN LIBRARIES
# ==============================
foreach( plugin ${BALL_LAURUS_PLUGINS} )
    # Create a library corresponding to 'plugin'
    add_library(
      ${plugin}
      SHARED
      ${${plugin}_SOURCES}
      )

    # Configure include directories for 'plugin'
    target_include_directories(
      ${plugin}
      PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    )

    # On Darwin (unlike on Linux), undefined symbols in shared objects are not
    # allowed at the end of the link-edit. The plugins defined here:
    #  - _are_ shared objects
    #  - reference symbols from LLVM shared libraries, i.e. symbols which are
    #    undefined until those shared objects are loaded in memory (and hence
    #    _undefined_ during static linking)
    # The build will fail with errors like this:
    #    "Undefined symbols for architecture x86_64"
    # with various LLVM symbols being undefined. Since those symbols are later
    # loaded and resolved at runtime, these errors are false positives.
    # This behaviour can be modified via the '-undefined' OS X linker flag as
    # follows.
    target_link_libraries(
      ${plugin}
      "$<$<PLATFORM_ID:Darwin>:-undefined dynamic_lookup>"
      )
endforeach()
