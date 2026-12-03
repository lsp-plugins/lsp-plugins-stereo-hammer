/*
 * Copyright (C) 2026 Linux Studio Plugins Project <https://lsp-plug.in/>
 *           (C) 2026 Vladimir Sadovnikov <sadko4u@gmail.com>
 *
 * This file is part of lsp-plugins-stereo-scissors
 * Created on: 08 ноя 2026 г.
 *
 * lsp-plugins-stereo-scissors is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * lsp-plugins-stereo-scissors is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with lsp-plugins-stereo-scissors. If not, see <https://www.gnu.org/licenses/>.
 */

#include <lsp-plug.in/plug-fw/meta/ports.h>
#include <lsp-plug.in/plug-fw/meta/registry.h>
#include <lsp-plug.in/shared/meta/developers.h>
#include <private/meta/stereo_scissors.h>

#define LSP_PLUGINS_STEREO_SCISSORS_VERSION_MAJOR       1
#define LSP_PLUGINS_STEREO_SCISSORS_VERSION_MINOR       0
#define LSP_PLUGINS_STEREO_SCISSORS_VERSION_MICRO       0

#define LSP_PLUGINS_STEREO_SCISSORS_VERSION  \
    LSP_MODULE_VERSION( \
        LSP_PLUGINS_STEREO_SCISSORS_VERSION_MAJOR, \
        LSP_PLUGINS_STEREO_SCISSORS_VERSION_MINOR, \
        LSP_PLUGINS_STEREO_SCISSORS_VERSION_MICRO  \
    )

namespace lsp
{
    namespace meta
    {
        //-------------------------------------------------------------------------
        // Plugin metadata

        static const port_item_t input_modes[] =
        {
            { "Stereo",             "stereo_scissors.monitoring.stereo"       },
            { "Mid/Side",           "stereo_scissors.monitoring.mid_side"     },
            { "Side/Mid",           "stereo_scissors.monitoring.side_mid"     },

            { NULL, NULL }
        };

        static const port_item_t clipping_functions[] =
        {
            { "Off",                "sigmoid.off"                           },
            { "Hard clip",          "sigmoid.hardclip"                      },
            { "Parabolic",          "sigmoid.parabolic"                     },
            { "Sine",               "sigmoid.sine"                          },
            { "Logistic",           "sigmoid.logistic"                      },
            { "Arctangent",         "sigmoid.arctangent"                    },
            { "Hyperbolic tangent", "sigmoid.hyperbolic_tangent"            },
            { "Guidermannian",      "sigmoid.guidermannian"                 },
            { "Error function",     "sigmoid.error_function"                },
            { "Smoothstep",         "sigmoid.smoothstep"                    },
            { "Smootherstep",       "sigmoid.smootherstep"                  },
            { "Circle",             "sigmoid.circle"                        },

            { NULL, NULL }
        };

        static const port_item_t measuring_stages[] =
        {
            { "Pre-gain",           "stereo_scissors.measure.pre_gain"        },
            { "Panning",            "stereo_scissors.measure.panning"         },
            { "Pre-balance",        "stereo_scissors.measure.pre_balance"     },
            { "Rotation",           "stereo_scissors.measure.rotation"        },
            { "Filter",             "stereo_scissors.measure.filter"          },
            { "Post-gain",          "stereo_scissors.measure.post_gain"       },
            { "Post-balance",       "stereo_scissors.measure.post_balance"    },
            { "Delay",              "stereo_scissors.measure.delay"           },
            { NULL, NULL }
        };

        static const port_item_t monitoring_selectors[] =
        {
            { "Stereo",             "stereo_scissors.monitoring.stereo"            },
            { "Inverse Stereo",     "stereo_scissors.monitoring.inverse_stereo"    },
            { "Mono",               "stereo_scissors.monitoring.mono"              },
            { "Side",               "stereo_scissors.monitoring.side"              },
            { "Sides",              "stereo_scissors.monitoring.sides"             },
            { "Mid/Side",           "stereo_scissors.monitoring.mid_side"          },
            { "Side/Mid",           "stereo_scissors.monitoring.side_mid"          },
            { "Left Only",          "stereo_scissors.monitoring.left_only"         },
            { "Left",               "stereo_scissors.monitoring.left"              },
            { "Right",              "stereo_scissors.monitoring.right"             },
            { "Right Only",         "stereo_scissors.monitoring.right_only"        },
            { NULL, NULL }
        };

        static const port_item_t metering_selectors[] =
        {
            { "Pre",                "stereo_scissors.metering.pre"                },
            { "Post",               "stereo_scissors.metering.post"               },
            { NULL, NULL }
        };

        static const port_item_t eq_slopes[] =
        {
            { "6 dB/oct",           "eq.slope.6dbo"                             },
            { "12 dB/oct",          "eq.slope.12dbo"                            },
            { "18 dB/oct",          "eq.slope.18dbo"                            },
            { "24 dB/oct",          "eq.slope.24dbo"                            },
            { "48 dB/oct",          "eq.slope.48dbo"                            },
            { "72 dB/oct",          "eq.slope.72dbo"                            },
            { "96 dB/oct",          "eq.slope.96dbo"                            },
            { NULL, NULL }
        };

        static const port_t stereo_scissors_stereo_ports[] =
        {
            // Input and output audio ports
            PORTS_STEREO_PLUGIN,

            // Common controls
            BYPASS,
            COMBO("in_mode", "Input mode", "Input Mode", 0, input_modes),
            COMBO("monitor", "Monitoring mode", "Monitoring", 0, monitoring_selectors),
            COMBO("meter", "Metering position", "Metering", 0, metering_selectors),
            CONTROL("trim", "Signal trim", "Trim", U_DB, stereo_scissors_metadata::TRIM),
            TRIGGER("r_llufs", "Reset Long-Term Lufs Meter", "Reset LLUFS"),
            TRIGGER("r_ilufs", "Reset Integrated Lufs Meter", "Reset ILUFS"),

            // Input
            IN_GAIN,
            COMBO("in_cf", "Input clipping function", "Clip In", 0, clipping_functions),
            CONTROL("in_cth", "Input clipping threshold", "Thresh In", U_DB, stereo_scissors_metadata::CLIP_THRESH),
            CONTROL("in_kn", "Input clipping knee", "Knee In", U_DB, stereo_scissors_metadata::CLIP_KNEE),
            METER_OUT_GAIN("in_cml", "Input clipping meter left", GAIN_AMP_0_DB),
            METER_OUT_GAIN("in_cmr", "Input clipping meter right", GAIN_AMP_0_DB),

            // Stereo stage
            SWITCH("lr_on", "Stereo processor on", "Stereo On", 1),
            SWITCH("lr_ph", "Stereo phase invert", "Phase L/R", 0),
            CONTROL("lr_tl", "Left trim", "Trim L", U_DB, stereo_scissors_metadata::TRIM),
            CONTROL("lr_tr", "Right trim", "Trim R", U_DB, stereo_scissors_metadata::TRIM),
            AMP_GAIN100("lr_blg", "Left pre-gain", "Pre-Gain L", GAIN_AMP_0_DB),
            AMP_GAIN100("lr_brg", "Right pre-gain", "Pre-Gain R", GAIN_AMP_0_DB),
            SWITCH("lr_bpl", "Left pre-invert phase", "Pre-Phase L", 0),
            SWITCH("lr_bpr", "Right pre-invert phase", "Pre-Phase R", 0),
            PAN_CTL("lr_pl", "Pan left", "Pan L", -100.0f),
            PAN_CTL("lr_pr", "Pan right", "Pan R", 100.0f),
            PAN_CTL("lr_bbal", "Stereo pre-balance", "Pre-Bal L/R", 0.0f),
            CYC_CONTROL("lr_rot", "Stereo rotate", "Rotate L/R", U_DEG, stereo_scissors_metadata::ROTATE),
            SWITCH("lr_flt", "DC cut enable", "DC Cut On", 0),
            COMBO("lr_slp", "DC cut slope", "DC Slope", 3, eq_slopes),
            LOG_CONTROL_DFL("lr_freq", "DC cut frequency", "DC Freq", U_HZ, stereo_scissors_metadata::FILTER_FREQ, 5.0f),
            AMP_GAIN100("lr_alg", "Left post-gain", "Post-Gain L", GAIN_AMP_0_DB),
            AMP_GAIN100("lr_arg", "Right post-gain", "Post-Gain R", GAIN_AMP_0_DB),
            SWITCH("lr_apl", "Left post-invert phase", "Post-Phase L", 0),
            SWITCH("lr_apr", "Right post-invert phase", "Post-Phase R", 0),
            PAN_CTL("lr_abal", "Stereo post-balance", "Post-Bal L/R", 0.0f),
            CONTROL("lr_dly", "Stereo delay shift", "L/R Delay", U_MSEC, stereo_scissors_metadata::DELAY_SHIFT),
            COMBO("lr_msr", "Stereo measure place", "L/R Measure", 7, measuring_stages),
            METER_OUT_GAIN("lr_mll", "Measued level meter left", GAIN_AMP_P_36_DB),
            METER_OUT_GAIN("lr_mlr", "Measued level meter right", GAIN_AMP_P_36_DB),

            // Mid/Side stage
            SWITCH("ms_on", "Mid/Side processor On", "M/S On", 1),
            SWITCH("ms_ph", "Mid/Side phase invert", "Phase M/S", 0),
            CONTROL("ms_tm", "Mid trim", "Trim M", U_DB, stereo_scissors_metadata::TRIM),
            CONTROL("ms_ts", "Side trim", "Trim S", U_DB, stereo_scissors_metadata::TRIM),
            AMP_GAIN100("ms_bmg", "Mid pre-gain", "Pre-Gain M", GAIN_AMP_0_DB),
            AMP_GAIN100("ms_bsg", "Side pre-gain", "Pre-Gain S", GAIN_AMP_0_DB),
            SWITCH("ms_bpm", "Mid pre-invert phase", "Pre-Phase M", 0),
            SWITCH("ms_bps", "Side pre-invert phase", "Pre-Phase S", 0),
            PAN_CTL("ms_pm", "Pan mid", "Pan M", -100.0f),
            PAN_CTL("ms_ps", "Pan side", "Pan S", 100.0f),
            PAN_CTL("ms_bbal", "Mid/Side pre-balance", "Pre-Bal M/S", 0.0f),
            CYC_CONTROL("ms_rot", "Mid/Side rotate", "Rotate M/S", U_DEG, stereo_scissors_metadata::ROTATE),
            SWITCH("ms_flt", "Side cut enable", "Side Cut On", 0),
            COMBO("ms_slp", "Side cut slope", "Side Slope", 1, eq_slopes),
            LOG_CONTROL_DFL("ms_freq", "Side cut frequency", "Side Freq", U_HZ, stereo_scissors_metadata::FILTER_FREQ, 150.0f),
            AMP_GAIN100("ms_amg", "Mid post-gain", "Post-Gain M", GAIN_AMP_0_DB),
            AMP_GAIN100("ms_asg", "Side post-gain", "Post-Gain S", GAIN_AMP_0_DB),
            SWITCH("ms_apm", "Mid post-invert phase", "Post-Phase M", 0),
            SWITCH("ms_aps", "Side post-invert phase", "Post-Phase S", 0),
            PAN_CTL("ms_abal", "Mid/Side post-balance", "Post-Bal M/S", 0.0f),
            CONTROL("ms_dly", "Mid/Side delay shift", "M/S Delay", U_MSEC, stereo_scissors_metadata::DELAY_SHIFT),
            COMBO("ms_msr", "Mid/Side measure place", "M/S Measure", 7, measuring_stages),
            METER_OUT_GAIN("ms_mlm", "Measued level meter mid", GAIN_AMP_P_36_DB),
            METER_OUT_GAIN("ms_mls", "Measued level meter side", GAIN_AMP_P_36_DB),

            // Output
            OUT_GAIN,
            COMBO("out_cf", "Output clipping function", "Clip Out", 0, clipping_functions),
            CONTROL("out_cth", "Output clipping threshold", "Thresh Out", U_DB, stereo_scissors_metadata::CLIP_THRESH),
            CONTROL("out_kn", "Output clipping knee", "Knee Out", U_DB, stereo_scissors_metadata::CLIP_KNEE),
            METER_OUT_GAIN("out_cml", "Output clipping meter left", GAIN_AMP_0_DB),
            METER_OUT_GAIN("out_cmr", "Output clipping meter right", GAIN_AMP_0_DB),

            // Metering
            CONTROL("goniohs", "Goniometer strobe history size", "Gonio history", U_NONE, stereo_scissors_metadata::GONIO_HISTORY),
            LOG_CONTROL("goniond", "Maximum dots for plotting goniometer", "Max dots", U_NONE, stereo_scissors_metadata::GONIO_DOTS),
            SWITCH("gon_in", "Show input goniometer", "Gonio In", 1),
            SWITCH("gon_out", "Show output goniometer", "Gonio Out", 1),
            SWITCH("mtr_in", "Input signal metering", "Meter In", 1),
            SWITCH("mtr_out", "Output signal metering", "Meter Out", 1),
            CONTROL("zoom", "Zoom", "Gonio Zoom", U_DB, stereo_scissors_metadata::GONIO_SCALE),
            STREAM("gon", "Goniometer stream buffer", 5, 128, 0x8000),
            METER("in_cm", "Input Correlation meter", U_PERCENT, stereo_scissors_metadata::CORRELATION),
            METER("out_cm", "Output Correlation meter", U_PERCENT, stereo_scissors_metadata::CORRELATION),
            METER("in_pm", "Input panorama meter", U_PERCENT, stereo_scissors_metadata::PANOMETER),
            METER("out_pm", "Output panorama meter", U_PERCENT, stereo_scissors_metadata::PANOMETER),
            METER("in_ms", "Input mid/side balance meter", U_PERCENT, stereo_scissors_metadata::MSBALANCE),
            METER("out_ms", "Output mid/side balance meter", U_PERCENT, stereo_scissors_metadata::MSBALANCE),
            METER("i_mlufs", "Input Momentary LUFS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("o_mlufs", "Output Momentary LUFS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("i_slufs", "Input Short-Term LUFS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("o_slufs", "Output Short-Term LUFS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("i_llufs", "Input Long-Term LUFS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("o_llufs", "Output Long-Term LUFS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("i_ilufs", "Input Integrated LUFS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("o_ilufs", "Output Integrated LUFS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("i_rms", "Input RMS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("o_rms", "Output RMS meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("i_tp", "Input True Peak meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("o_tp", "Output True Peak meter", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),

            METER("ilm_l", "Input level meter left", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("ilm_r", "Input level meter right", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("olm_l", "Output level meter left", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),
            METER("olm_r", "Output level meter right", U_GAIN_AMP, stereo_scissors_metadata::LOUD_METER),

            PORTS_END
        };

        static const int plugin_classes[]       = { C_UTILITY, -1 };
        static const int clap_features_stereo[] = { CF_AUDIO_EFFECT, CF_UTILITY, CF_STEREO, -1 };

        const meta::bundle_t stereo_scissors_bundle =
        {
            "stereo_scissors",
            "Stereo Scissors",
            B_UTILITIES,
            "", // TODO: provide ID of the video on YouTube
            "A plugin that allows to manipulate stereo signal parameters like Mid/Side balance, "
            "Panning and Balance, stereo field rotation and more."
        };

        const plugin_t stereo_scissors =
        {
            "Stereo Scissors",
            "Stereo Scissors",
            "Stereo Scissors",
            "SS1",
            &developers::v_sadovnikov,
            "stereo_scissors",
            {
                LSP_LV2_URI("stereo_scissors"),
                LSP_LV2UI_URI("stereo_scissors"),
                "ss1s",
                LSP_VST3_UID("ss1     ss1s"),
                LSP_VST3UI_UID("ss1     ss1s"),
                LSP_LADSPA_STEREO_SCISSORS_BASE + 0,
                LSP_LADSPA_URI("stereo_scissors"),
                LSP_CLAP_URI("stereo_scissors"),
                LSP_GST_UID("stereo_scissors"),
            },
            LSP_PLUGINS_STEREO_SCISSORS_VERSION,
            plugin_classes,
            clap_features_stereo,
            E_DUMP_STATE,
            stereo_scissors_stereo_ports,
            "util/stereo_scissors.xml",
            NULL,
            stereo_plugin_port_groups,
            &stereo_scissors_bundle,
            1
        };
        LSP_REGISTER_METADATA(stereo_scissors);

    } /* namespace meta */
} /* namespace lsp */



