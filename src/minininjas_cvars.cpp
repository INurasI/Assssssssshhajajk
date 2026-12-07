// Cvar definitions shared by the Android ring reader path.
//
// Provenance: new file (GPL-3.0-or-later) of the Mini Ninjas Android port.
// Names and defaults ported from the BSD-3 deko3d backend
// (nx-mod/rexglue-sdk-nx sdk/src/x360/deko/destinos.cpp and friends), where
// the Switch build defines them. src/minininjas_gpu.cpp declares them and the
// ring reader's setup writes the values the game needs; the Android build links
// no deko backend, so the definitions live here (referenced cvars must exist at
// link time).

#include <rex/cvar.h>

// --- deko3d group (render-target setup the Mini Ninjas ring reader sets) ----
#if MINININJAS_ANDROID
// Defined in the SDK only by the Switch input driver (not compiled here);
// the app layer reads it via mininicjas_app.h.
REXCVAR_DEFINE_BOOL(input_service_shortcuts, false, "Input",
    "Enable OS-level input service shortcuts (disabled on Android)");
#endif

REXCVAR_DEFINE_BOOL(deko_altura_destino_ajustada, false, "deko3d",
                    "Allocate only the requested render-target rows.");
REXCVAR_DEFINE_INT32(deko_altura_minima_destino, 720, "deko3d",
                     "Minimum render-target height in guest pixels.");
REXCVAR_DEFINE_BOOL(deko_edram_baldosas, false, "deko3d",
                    "Tile ownership tracking for EDRAM surfaces.");
REXCVAR_DEFINE_BOOL(deko_minininjas_full_frame, false, "deko3d",
                    "Expand the Mini Ninjas 4x-tile scene region to a full frame.");
REXCVAR_DEFINE_INT32(deko_minininjas_full_frame_depth_info, 0x2D0, "deko3d",
                     "Expected RB_DEPTH_INFO of the full-frame scene.");
REXCVAR_DEFINE_INT32(deko_msaa_minimo_pitch_muestras, 1600, "deko3d",
                     "Minimum sample-space pitch for MSAA allocation.");
REXCVAR_DEFINE_INT32(deko_partial_submit_draws, 0, "deko3d",
                     "Submit after this many draws (0 disables).");
REXCVAR_DEFINE_BOOL(deko_perfil_cpu_dibujos, true, "deko3d",
                    "CPU profiling counters for draws.");
REXCVAR_DEFINE_BOOL(deko_resolver_cuatro_franjas, false, "deko3d",
                    "Guarded four-strip resolve sequence for full-frame regions.");

// --- NFSMW-named group (renderer shortcuts; disabled for Mini Ninjas until
// validated, as the ring reader's setup does) -------------------------------
REXCVAR_DEFINE_BOOL(nfsmw_dk_borrado_color_aplazado, true, "NFSMW",
                    "Defer color clears until the target is next used.");
REXCVAR_DEFINE_BOOL(nfsmw_dk_borrado_z_aplazado, true, "NFSMW",
                    "Defer depth clears until the target is next used.");
REXCVAR_DEFINE_BOOL(nfsmw_dk_borrar_area_util, true, "NFSMW",
                    "Clear only the used area of a target.");
REXCVAR_DEFINE_BOOL(nfsmw_dk_geometria_muestreo, true, "NFSMW",
                    "Sample-space geometry handling for 4x MSAA.");
REXCVAR_DEFINE_INT32(nfsmw_dk_perfil_gpu_s, 20, "NFSMW",
                     "GPU profiling interval in seconds.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_cielo_aplazado, true, "NFSMW",
                    "Deferred sky rendering.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_frontal_perezoso, true, "NFSMW",
                    "Keep the frontbuffer snapshot lazy until sampled.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_intercambiar_sin_borrado, true, "NFSMW",
                    "Swap without an extra clear.");
REXCVAR_DEFINE_INT32(nfsmw_nativo_huellas_kb_fotograma, 6144, "NFSMW",
                     "Footprint budget in KiB per frame.");
REXCVAR_DEFINE_INT32(nfsmw_nativo_huellas_muestreo, 8, "NFSMW",
                     "Footprint sampling interval.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_pcf_barato, true, "NFSMW",
                    "Cheap PCF shadow filtering.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_ps_solo_alfa, true, "NFSMW",
                    "Pixel shaders that only write alpha.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_resolver_sin_copia, true, "NFSMW",
                    "Resolve without an intermediate copy.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_saltar_borrados_repetidos, true, "NFSMW",
                    "Skip repeated identical clears.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_saltar_invisibles, true, "NFSMW",
                    "Skip invisible draws.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_sin_desenfoque, true, "NFSMW",
                    "Disable the blur pass.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_sin_ps_sin_color, true, "NFSMW",
                    "Skip pixel shaders that write no color.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_sombra_minimo, true, "NFSMW",
                    "Minimum shadow settings.");
REXCVAR_DEFINE_BOOL(nfsmw_nativo_z_temprana, true, "NFSMW",
                    "Early depth.");
REXCVAR_DEFINE_BOOL(nfsmw_sombras_sin_vegetacion, true, "NFSMW",
                    "Shadows without vegetation.");
