# Patch applied to SFML's sources by FetchContent (see Dependencies.cmake).
#
# SFML 3 contains complete Retina / high-DPI support on macOS — window sizes,
# mouse positions and the OpenGL surface are all converted to backing pixels —
# but window creation hard-codes it off, so the window renders at half the
# display's resolution and macOS upscales it (blurry on Retina and 4K screens).
# This flips that switch so the plot and UI render at native resolution.
#
# Run as: cmake -P SfmlMacHighDpi.cmake   (working directory: SFML source root)

include("${CMAKE_CURRENT_LIST_DIR}/PatchFile.cmake")

# Only the constructor used for windows SFML creates itself (initWithMode:)
# sets m_highDpi right before choosing between fullscreen and windowed setup.
set(original "        m_highDpi       = NO;\n\n        if (m_fullscreen)")
set(patched  "        m_highDpi       = YES; // patched: render at native (Retina / 4K) resolution\n\n        if (m_fullscreen)")

gc_patch_file("src/SFML/Window/macOS/SFWindowController.mm" "${original}" "${patched}")
