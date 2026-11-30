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

#ifndef PRIVATE_META_STEREO_SCISSORS_H_
#define PRIVATE_META_STEREO_SCISSORS_H_

#include <lsp-plug.in/plug-fw/meta/types.h>
#include <lsp-plug.in/plug-fw/const.h>

namespace lsp
{
    //-------------------------------------------------------------------------
    // Plugin metadata
    namespace meta
    {
        typedef struct stereo_scissors_metadata
        {
            static constexpr size_t GONIO_REFRESH_RATE          = 20;
            static constexpr float  CORR_PERIOD                 = 100.0f;
            static constexpr float  LLUFS_TIME                  = 20.0f;                // 20 seconds for long-term LUFS
            static constexpr float  PEAK_HOLD_TIME              = 5000.0f;              // 5 seconds hold time for peaks
            static constexpr float  PEAK_RELEASE_TIME           = 200.0f;               // 200 milliseconds release time for peaks

            static constexpr float  BOOST_MIN                   = -60.0f;               // Boost gain minimum
            static constexpr float  BOOST_MAX                   = 60.0f;                // Boost gain maximum
            static constexpr float  BOOST_DFL                   = 0.0f;                 // Default boost gain
            static constexpr float  BOOST_STEP                  = 0.1f;                 // Boost gain step

            static constexpr float  DELAY_SHIFT_MIN             = -50.0f;               // Min delay shift between channels
            static constexpr float  DELAY_SHIFT_MAX             = 50.0f;                // Max delay shift between channels
            static constexpr float  DELAY_SHIFT_DFL             = 0.0f;                 // Default delay shift between channels
            static constexpr float  DELAY_SHIFT_STEP            = 0.1f;                 // Delay shift step

            static constexpr float  ROTATE_MIN                  = -720.0f;              // Min channel rotation
            static constexpr float  ROTATE_MAX                  = 720.0f;               // Max channel rotation
            static constexpr float  ROTATE_DFL                  = 0.0f;                 // Default channel rotation
            static constexpr float  ROTATE_STEP                 = 0.25f;                // Channel rotation step

            static constexpr float  GONIO_DOTS_MIN              = 512.0f;               // Minimum dots in goniometer
            static constexpr float  GONIO_DOTS_MAX              = 8192.0f;              // Maximum dots in goniometer
            static constexpr float  GONIO_DOTS_DFL              = 2048.0f;              // Default number of dots in goniometer
            static constexpr float  GONIO_DOTS_STEP             = 0.01f;                // Configuration step

            static constexpr float  GONIO_SCALE_MIN             = -36;                  // Maximum goniometer scale
            static constexpr float  GONIO_SCALE_MAX             = 36;                   // Minimum goniometer scale
            static constexpr float  GONIO_SCALE_DFL             = 0;                    // Default goniometer scale
            static constexpr float  GONIO_SCALE_STEP            = 0.05f;                // Goniometer scale step

            static constexpr size_t GONIO_HISTORY_MAX           = 10;                   // Maximum history for goniometer
            static constexpr size_t GONIO_HISTORY_MIN           = 0;                    // Minimum history for goniometer
            static constexpr size_t GONIO_HISTORY_DFL           = 5;                    // Default history for goniometer
            static constexpr size_t GONIO_HISTORY_STEP          = 1;                    // Step for goniometer

            static constexpr float  CORRELATION_MIN             = -100.0f;              // Minimum correlation value
            static constexpr float  CORRELATION_MAX             = 100.0f;               // Maximum correlation value
            static constexpr float  CORRELATION_DFL             = 0.0f;                 // Default correlation value
            static constexpr float  CORRELATION_STEP            = 0.001f;               // Correlation step

            static constexpr float  PANOMETER_MIN               = -100.0f;              // Minimum panometer value
            static constexpr float  PANOMETER_MAX               = 100.0f;               // Maximum panometer value
            static constexpr float  PANOMETER_DFL               = 0.0f;                 // Default panometer value
            static constexpr float  PANOMETER_STEP              = 0.001f;               // Panometer step

            static constexpr float  MSBALANCE_MIN               = -100.0f;              // Minimum mid/side balance value
            static constexpr float  MSBALANCE_MAX               = 100.0f;               // Maximum mid/side balance value
            static constexpr float  MSBALANCE_DFL               = 0.0f;                 // Default mid/side balance value
            static constexpr float  MSBALANCE_STEP              = 0.001f;               // Mid/Side balance step

            static constexpr float  LOUD_METER_MIN              = GAIN_AMP_M_INF_DB;    // Loudness meter minimum
            static constexpr float  LOUD_METER_MAX              = GAIN_AMP_P_24_DB;     // Loudness meter maximum
            static constexpr float  LOUD_METER_DFL              = GAIN_AMP_M_INF_DB;    // Loudness meter default
            static constexpr float  LOUD_METER_STEP             = 0.01f;                // Loudness meter step

            static constexpr float  CLIP_KNEE_MIN               = -24.0f;               // Minimum clipping knee
            static constexpr float  CLIP_KNEE_MAX               = 0.0f;                 // Maximum clipping knee
            static constexpr float  CLIP_KNEE_DFL               = -3.0f;                // Default clipping knee
            static constexpr float  CLIP_KNEE_STEP              = 0.01f;                // Clipping knee step

            static constexpr float  CLIP_THRESH_MIN             = -72.0f;               // Minimum clipping threshold
            static constexpr float  CLIP_THRESH_MAX             = 0.0f;                 // Maximum clipping threshold
            static constexpr float  CLIP_THRESH_DFL             = 0.0f;                 // Default clipping threshold
            static constexpr float  CLIP_THRESH_STEP            = 0.05f;                // Clipping threshold step

            static constexpr float  FILTER_FREQ_MIN             = 5.0f;                 // Minimum filter frequency
            static constexpr float  FILTER_FREQ_MAX             = 500.0f;               // Maximum filter frequency
            static constexpr float  FILTER_FREQ_DFL             = 10.0f;                // Default filter frequency
            static constexpr float  FILTER_FREQ_STEP            = 0.001f;               // Filter frequency step

        } stereo_scissors_metadata;

        // Plugin type metadata
        extern const plugin_t stereo_scissors;

    } /* namespace meta */
} /* namespace lsp */

#endif /* PRIVATE_META_STEREO_SCISSORS_H_ */
