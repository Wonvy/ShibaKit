include(cmake/NuGet.cmake)

function(shibakit_add_webview2 target)
  if(CMAKE_VS_PLATFORM_NAME STREQUAL "ARM64")
    set(architecture arm64)
  elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(architecture x64)
  else()
    set(architecture x86)
  endif()

  shibakit_nuget_package(webview Microsoft.Web.WebView2 1.0.3179.45
    70bd381c5d67f97a6a80294001cde125ab5b24b6d36098ad901d8e15efd752d0)

  target_include_directories(${target} PRIVATE "${webview}/build/native/include")
  target_compile_definitions(${target} PUBLIC SHIBAKIT_WEB_SETTINGS=1)
  target_link_libraries(${target} PUBLIC
    "${webview}/build/native/${architecture}/WebView2LoaderStatic.lib"
    dwmapi shlwapi windowscodecs ole32 uuid version)
endfunction()
