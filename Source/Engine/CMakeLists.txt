#=============================================================================
# Engine - actors, levels, rendering front end, networking, script natives.
#=============================================================================

project(Engine CXX)

file(GLOB SRC_FILES CONFIGURE_DEPENDS "Src/*.cpp")

add_library(${PROJECT_NAME} ${LIB_TYPE} ${SRC_FILES})

target_include_directories(${PROJECT_NAME}
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Inc
         ${CMAKE_SOURCE_DIR}/Thirdparty/RoQ/Inc
         ${CMAKE_SOURCE_DIR}/Thirdparty/IFC/Inc
         ${CMAKE_SOURCE_DIR}/Thirdparty/metoolkit/include
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Src
          ${CMAKE_SOURCE_DIR}/Thirdparty/nvTriStrip/Inc
)

# See Source/Core/CMakeLists.txt for why GPackage is G<pkg>Package.
target_compile_definitions(${PROJECT_NAME} PRIVATE
  GPackage=GEnginePackage
  ThisPackage=Engine
)

target_link_libraries(${PROJECT_NAME} PUBLIC Core roq)
