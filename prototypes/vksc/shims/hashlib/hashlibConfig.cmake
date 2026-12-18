if(NOT TARGET hashlib::hashlib)
  add_library(hashlib::hashlib INTERFACE IMPORTED)
  set_target_properties(hashlib::hashlib PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/include")
endif()
