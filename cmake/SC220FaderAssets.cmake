# Canonical production artwork list; shared by the GUI-only preview.
get_filename_component(_sc220_fader_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(SC220_FADER_ASSETS
    "${_sc220_fader_root}/assets/ui/sc220_thumb_mic.svg"
    "${_sc220_fader_root}/assets/ui/sc220_thumb_music.svg"
    "${_sc220_fader_root}/assets/ui/sc220_thumb_master.svg")
