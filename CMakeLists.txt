# Repo-local Zephyr module code (Astralis per-key RGB). Board files load via board_root.
if(CONFIG_ASTRALIS_RGB)
  target_sources(app PRIVATE src/astralis_rgb.c src/astralis_effect.c)
  target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()
