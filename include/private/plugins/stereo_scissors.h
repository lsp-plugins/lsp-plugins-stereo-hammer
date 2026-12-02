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

#ifndef PRIVATE_PLUGINS_STEREO_SCISSORS_H_
#define PRIVATE_PLUGINS_STEREO_SCISSORS_H_

#include <lsp-plug.in/dsp-units/ctl/Bypass.h>
#include <lsp-plug.in/dsp-units/filters/Filter.h>
#include <lsp-plug.in/dsp-units/meters/Correlometer.h>
#include <lsp-plug.in/dsp-units/meters/ILUFSMeter.h>
#include <lsp-plug.in/dsp-units/meters/LoudnessMeter.h>
#include <lsp-plug.in/dsp-units/meters/Panometer.h>
#include <lsp-plug.in/dsp-units/meters/PeakMeter.h>
#include <lsp-plug.in/dsp-units/meters/TruePeakMeter.h>
#include <lsp-plug.in/dsp-units/misc/sigmoid.h>
#include <lsp-plug.in/dsp-units/util/Delay.h>
#include <lsp-plug.in/dsp-units/util/Sidechain.h>
#include <lsp-plug.in/plug-fw/plug.h>
#include <private/meta/stereo_scissors.h>

namespace lsp
{
    namespace plugins
    {
        /**
         * Base class for the latency compensation delay
         */
        class stereo_scissors: public plug::Module
        {
            protected:
                enum measure_t
                {
                    M_PRE_GAIN,
                    M_PANNING,
                    M_PRE_BALANCE,
                    M_ROTATION,
                    M_FILTER,
                    M_POST_GAIN,
                    M_POST_BALANCE,
                    M_DELAY,
                };

                enum input_t
                {
                    INP_STEREO,
                    INP_MID_SIDE,
                    INP_SIDE_MID,
                };

                enum monitoring_t
                {
                    MON_STEREO,
                    MON_INVERSE_STEREO,
                    MON_MONO,
                    MON_SIDE,
                    MON_SIDES,
                    MON_MID_SIDE,
                    MON_SIDE_MID,
                    MON_LEFT_ONLY,
                    MON_LEFT,
                    MON_RIGHT,
                    MON_RIGHT_ONLY,
                };

                enum metering_t
                {
                    METERING_PRE,
                    METERING_POST,
                };

                enum meter_position_t
                {
                    MTRP_IN,
                    MTRP_OUT,

                    MTRP_TOTAL
                };

                enum meter_value_t
                {
                    MTR_CORRELATION,
                    MTR_PANORAMA,
                    MTR_MSBALANCE,
                    MTR_MLUFS,
                    MTR_SLUFS,
                    MTR_LLUFS,
                    MTR_ILUFS,
                    MTR_RMS,
                    MTR_TRUE_PEAK,

                    MTR_TOTAL,
                };

                enum filter_slope_t
                {
                    FSLOPE_OFF,
                    FSLOPE_6DBO,
                    FSLOPE_12DBO,
                    FSLOPE_18DBO,
                    FSLOPE_24DBO,
                    FSLOPE_48DBO,
                    FSLOPE_72DBO,
                    FSLOPE_96DBO,
                };

                typedef struct clipper_t
                {
                    dspu::sigmoid::function_t   hFunc;          // Sigmoid function
                    float                       fThreshold;     // Threshold
                    float                       fReduce;        // Reduction
                    float                       fKnee;          // Knee
                    float                       fScaling;       // Scaling factor
                    float                       fPreGainOld;    // Pre-gain old
                    float                       fPreGainNew;    // Pre-gain new
                    float                       fPostGainOld;   // Post-gain old
                    float                       fPostGainNew;   // Post-gain new
                    float                       fLevel[2];      // Maximum input gain level

                    plug::IPort                *pGain;          // Gain port
                    plug::IPort                *pFunc;          // Function port
                    plug::IPort                *pThreshold;     // Threshold port
                    plug::IPort                *pKnee;          // Knee port
                    plug::IPort                *pClip[2];       // Clipping meters
                } clipper_t;

                typedef struct stage_param_t
                {
                    float               fTrim[2];               // Post-Delay trim compensation
                    float               fPreGain[2];            // Pre-gain
                    float               fPan[2];                // Panning
                    float               fPostGain[2];           // Post-gain
                    float               fDelay[2];              // Delay
                    float               fPreBalance;            // Pre-balance
                    float               fPostBalance;           // Post-balance
                    float               fRotate;                // Rotation angle
                    float               fRotateCos;             // Cosine of the rotation angle
                    float               fRotateSin;             // Sine of the rotation angle
                    float               fFilterFreq;            // Filter frequency
                    uint8_t             nFilterSlope;           // Filter slope
                } stage_param_t;

                typedef struct stage_t
                {
                    dspu::Delay         sDelay[2];
                    dspu::Bypass        sBypass[2];
                    dspu::Filter        sFilter[2];

                    stage_param_t       sOld;                   // Old (actual) settings
                    stage_param_t       sNew;                   // New (updated) settings
                    float               vMeasure[2];            // Measured values
                    uint8_t             nMeasure;               // Measurement selection

                    plug::IPort        *pOn;
                    plug::IPort        *pPhase;
                    plug::IPort        *pTrim[2];
                    plug::IPort        *pPreGain[2];
                    plug::IPort        *pPreInvert[2];
                    plug::IPort        *pPan[2];
                    plug::IPort        *pPreBalance;
                    plug::IPort        *pRotate;
                    plug::IPort        *pFilterOn;
                    plug::IPort        *pFilterSlope;
                    plug::IPort        *pFilterFreq;
                    plug::IPort        *pPostGain[2];
                    plug::IPort        *pPostInvert[2];
                    plug::IPort        *pPostBalance;
                    plug::IPort        *pDelayShift;
                    plug::IPort        *pMeasure;
                    plug::IPort        *pMeasureLvl[2];
                } stage_t;

                typedef struct meters_t
                {
                    float               vValues[MTR_TOTAL]; // Current values
                    dspu::Correlometer  sCorr;              // Correlometer
                    dspu::Panometer     sPanometer;         // Panometer
                    dspu::Panometer     sMSBalance;         // Mid/Side balance
                    dspu::LoudnessMeter sMLufs;             // Momentary LUFS meter
                    dspu::LoudnessMeter sSLufs;             // Short-term LUFS meter
                    dspu::ILUFSMeter    sLLufs;             // Long-term LUFS meter
                    dspu::ILUFSMeter    sILufs;             // Integrated loudness meter for an infinite period
                    dspu::Sidechain     sRMSMeter;          // RMS meter
                    dspu::TruePeakMeter sTPMeter[2];        // True Peak meters
                    dspu::PeakMeter     sTPPeak;            // True Peak peak meter

                    plug::IPort        *vPorts[MTR_TOTAL];  // Metering pots
                } meters_t;

                typedef struct channel_t
                {
                    // DSP processing modules
                    dspu::Bypass        sBypass;            // Bypass
                    dspu::TruePeakMeter sTPMeter;           // True peak meter
                    dspu::PeakMeter     sPKMeter;           // Peak meter

                    float               fLevelIn;           // Input level
                    float               fLevelOut;          // Output level

                    float              *vIn;                // Input buffer
                    float              *vOut;               // Output buffer

                    float              *vConvert;           // Conversion buffer
                    float              *vData;              // Data buffer
                    float              *vTemp[2];           // Temporary buffers

                    plug::IPort        *pIn;                // Input port
                    plug::IPort        *pOut;               // Output port

                    plug::IPort        *pLevelIn;           // Input level meter
                    plug::IPort        *pLevelOut;          // Output level meter
                } channel_t;

            protected:
                static dspu::sigmoid::function_t    vSigmoidFunctions[];

            protected:
                channel_t           vChannels[2];       // Audio channels
                clipper_t           sInClip;            // Input clipper
                clipper_t           sOutClip;           // Output clipper
                stage_t             sLRProc;            // Left/Right processing stage
                stage_t             sMSProc;            // Mid/Side processing stage
                meters_t            vMeters[MTRP_TOTAL];// Different meters

                float              *vBuffer[2];         // Temporary buffer for audio processing
                float              *vRamp[2];           // Ramping buffer

                uint32_t            nGonioStrobe;       // Counter for strobe signal of goniometer
                uint32_t            nGonioPeriod;       // Goniometer period
                uint8_t             nInMode;            // Input mode
                uint8_t             nMonitoring;        // Monitoring mode
                uint8_t             nMetering;          // Metering position
                float               fGonioScale;        // Goniometer scale

                plug::IPort        *pBypass;            // Bypass
                plug::IPort        *pInMode;            // Input mode
                plug::IPort        *pMonitoring;        // Monitoring mode
                plug::IPort        *pMetering;          // Monitoring mode
                plug::IPort        *pBoost;             // Boost

                plug::IPort        *pGonioScale;        // Goniometer scaling
                plug::IPort        *pGoniometer;        // Goniometer data
                plug::IPort        *pResetLLufs;        // Reset Long-term LUFS meter
                plug::IPort        *pResetILufs;        // Reset Integrated LUFS meter

                uint8_t            *pData;              // Allocated data

            protected:
                static inline float sign_min(float a, float b);
                static inline float sign_max(float a, float b);
                static void         construct_stage(stage_t *stage);
                static void         construct_stage_param(stage_param_t *param);
                static void         construct_meters(meters_t *meters);
                static void         bind_stage(stage_t *stage, size_t & port_id, plug::IPort **ports);
                static void         init_stage(stage_t *stage);
                static void         measure_levels(stage_t *stage, const float *a, const float *b, measure_t measure, size_t samples);
                static void         construct_clipper(clipper_t *clip);
                static void         bind_clipper(clipper_t *clip, size_t & port_id, plug::IPort **ports);
                static void         clip_channel(clipper_t *clip, float *out, const float *in, size_t samples);
                static float        clip_reduction(clipper_t *clip, float sample);

                static dspu::filter_type_t  decode_filter_type(uint8_t slope, bool allpass);
                static uint32_t             decode_filter_slope(uint32_t slope, bool allpass);
                static float                decode_filter_gain(uint32_t slope, bool allpass);
                static float                decode_filter_quality(uint32_t slope);

            protected:
                void                reset_meters();
                void                output_meters();
                void                update_stage_settings(stage_t *stage, bool mid_side);
                void                update_clip_settings(clipper_t *clip, float pre_gain, float post_gain);
                void                do_destroy();
                void                bind_buffers();
                void                advance_buffers(size_t samples);
                void                process_stage(
                                        stage_t *stage,
                                        float **ins, float **outs,
                                        size_t offset, size_t total, size_t samples);
                void                process_goniometer(float **ins, float **outs, size_t samples);
                bool                process_clipper(clipper_t *clip, float **ins, float **outs, size_t offset, size_t total, size_t samples);
                void                process_meters(meters_t *m, const float *a, const float *b, size_t samples);
                void                process_filters(stage_t *stage, float *a, float *b, size_t offset, size_t total, size_t samples);
                float               update_correlation(float value, dspu::Correlometer & corr, const float *a, const float *b, size_t samples);
                bool                apply_input(float **outs, float **ins, size_t samples);
                void                apply_monitoring(float **bufs, size_t samples);
                void                update_stage_sample_rate(stage_t *stage, long sr);

            public:
                explicit stereo_scissors(const meta::plugin_t *meta);
                stereo_scissors (const stereo_scissors &) = delete;
                stereo_scissors (stereo_scissors &&) = delete;
                virtual ~stereo_scissors() override;

                stereo_scissors & operator = (const stereo_scissors &) = delete;
                stereo_scissors & operator = (stereo_scissors &&) = delete;

                virtual void        init(plug::IWrapper *wrapper, plug::IPort **ports) override;
                virtual void        destroy() override;

            public:
                virtual void        update_sample_rate(long sr) override;
                virtual void        update_settings() override;
                virtual void        process(size_t samples) override;
                virtual void        dump(dspu::IStateDumper *v) const override;
        };

    } /* namespace plugins */
} /* namespace lsp */


#endif /* PRIVATE_PLUGINS_STEREO_SCISSORS_H_ */

