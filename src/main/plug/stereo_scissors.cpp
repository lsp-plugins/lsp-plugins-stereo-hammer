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

#include <lsp-plug.in/common/alloc.h>
#include <lsp-plug.in/common/debug.h>
#include <lsp-plug.in/dsp/dsp.h>
#include <lsp-plug.in/dsp-units/units.h>
#include <lsp-plug.in/plug-fw/meta/func.h>
#include <lsp-plug.in/shared/debug.h>

#include <lsp-plug.in/stdlib/math.h>

#include <private/plugins/stereo_scissors.h>

namespace lsp
{
    namespace plugins
    {
        /* The size of temporary buffer for audio processing */
        static constexpr size_t BUFFER_SIZE             = 0x200;
        static constexpr float TO_RADIANS               = float(M_PI/180.0f);
        static constexpr size_t EQ_SMOOTH_STEP          = 32;

        //---------------------------------------------------------------------
        // Plugin factory
        static const meta::plugin_t *plugins[] =
        {
            &meta::stereo_scissors,
        };

        static plug::Module *plugin_factory(const meta::plugin_t *meta)
        {
            return new stereo_scissors(meta);
        }

        static plug::Factory factory(plugin_factory, plugins, 1);

        //---------------------------------------------------------------------
        // Implementation
        dspu::sigmoid::function_t stereo_scissors::vSigmoidFunctions[] =
        {
            NULL,
            dspu::sigmoid::hard_clip,
            dspu::sigmoid::quadratic,
            dspu::sigmoid::sine,
            dspu::sigmoid::logistic,
            dspu::sigmoid::arctangent,
            dspu::sigmoid::hyperbolic_tangent,
            dspu::sigmoid::guidermannian,
            dspu::sigmoid::error,
            dspu::sigmoid::smoothstep,
            dspu::sigmoid::smootherstep,
            dspu::sigmoid::circle
        };


        stereo_scissors::stereo_scissors(const meta::plugin_t *meta):
            Module(meta)
        {
            // Initialize channels
            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c     = &vChannels[i];
                c->sBypass.construct();

                c->fLevelIn             = GAIN_AMP_M_INF_DB;
                c->fLevelOut            = GAIN_AMP_M_INF_DB;

                c->vIn                  = NULL;
                c->vOut                 = NULL;
                c->vConvert             = NULL;
                c->vData                = NULL;
                c->vTemp[0]             = NULL;
                c->vTemp[1]             = NULL;

                c->pIn                  = NULL;
                c->pOut                 = NULL;

                c->pLevelIn             = NULL;
                c->pLevelOut            = NULL;
            }

            construct_clipper(&sInClip);
            construct_clipper(&sOutClip);
            construct_stage(&sLRProc);
            construct_stage(&sMSProc);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                construct_meters(&vMeters[i]);

            // Initialize other parameters
            vBuffer[0]          = NULL;
            vBuffer[1]          = NULL;
            vRamp[0]            = NULL;
            vRamp[1]            = NULL;

            nGonioStrobe        = 0;
            nGonioPeriod        = 0;
            nInMode             = INP_STEREO;
            nMonitoring         = MON_STEREO;
            nMetering           = METERING_PRE;
            fGonioScale         = GAIN_AMP_0_DB;

            pBypass             = NULL;
            pInMode             = NULL;
            pMonitoring         = NULL;
            pMetering           = NULL;
            pBoost              = NULL;

            pGonioScale         = NULL;
            pGoniometer         = NULL;
            pResetLLufs         = NULL;
            pResetILufs         = NULL;

            pData               = NULL;
        }

        void stereo_scissors::construct_stage(stage_t *stage)
        {
            construct_stage_param(&stage->sOld);
            construct_stage_param(&stage->sNew);

            stage->vMeasure[0]      = GAIN_AMP_M_INF_DB;
            stage->vMeasure[1]      = GAIN_AMP_M_INF_DB;
            stage->nMeasure         = M_DELAY;

            stage->pOn              = NULL;
            stage->pPhase           = NULL;
            stage->pTrim[0]         = NULL;
            stage->pTrim[1]         = NULL;
            stage->pPreGain[0]      = NULL;
            stage->pPreGain[1]      = NULL;
            stage->pPreInvert[0]    = NULL;
            stage->pPreInvert[1]    = NULL;
            stage->pPan[0]          = NULL;
            stage->pPan[1]          = NULL;
            stage->pPreBalance      = NULL;
            stage->pRotate          = NULL;
            stage->pFilterOn        = NULL;
            stage->pFilterSlope     = NULL;
            stage->pRotate          = NULL;
            stage->pPostGain[0]     = NULL;
            stage->pPostGain[1]     = NULL;
            stage->pPostInvert[0]   = NULL;
            stage->pPostInvert[1]   = NULL;
            stage->pPostBalance     = NULL;
            stage->pDelayShift      = NULL;
            stage->pMeasure         = NULL;
            stage->pMeasureLvl[0]   = NULL;
            stage->pMeasureLvl[1]   = NULL;
        }

        void stereo_scissors::construct_stage_param(stage_param_t *param)
        {
            param->fTrim[0]         = GAIN_AMP_0_DB;
            param->fTrim[1]         = GAIN_AMP_0_DB;
            param->fPreGain[0]      = GAIN_AMP_0_DB;
            param->fPreGain[1]      = GAIN_AMP_0_DB;
            param->fPan[0]          = 0.0f;
            param->fPan[1]          = 1.0f;
            param->fPostGain[0]     = GAIN_AMP_0_DB;
            param->fPostGain[1]     = GAIN_AMP_0_DB;
            param->fDelay[0]        = 0.0f;
            param->fDelay[1]        = 0.0f;
            param->fPreBalance      = 0.0f;
            param->fPostBalance     = 0.0f;
            param->fRotate          = 0.0f;
            param->fRotateCos       = 1.0f;
            param->fRotateSin       = 0.0f;
            param->fFilterFreq      = meta::stereo_scissors_metadata::FILTER_FREQ_DFL;
            param->nFilterSlope     = FSLOPE_OFF;
        }

        void stereo_scissors::construct_meters(meters_t *meters)
        {
            for (size_t i=0; i<MTR_TOTAL; ++i)
            {
                meters->vValues[i]  = 0.0f;
                meters->vPorts[i]   = NULL;
            }
        }

        void stereo_scissors::construct_clipper(clipper_t *clip)
        {
            clip->pFunc         = NULL;
            clip->fThreshold    = GAIN_AMP_0_DB;
            clip->fKnee         = GAIN_AMP_M_3_DB;
            clip->fScaling      = 0.0f;
            clip->fPreGainOld   = GAIN_AMP_0_DB;
            clip->fPreGainNew   = GAIN_AMP_0_DB;
            clip->fPostGainOld  = GAIN_AMP_0_DB;
            clip->fPostGainNew  = GAIN_AMP_0_DB;

            clip->fLevel[0]     = GAIN_AMP_M_INF_DB;
            clip->fLevel[1]     = GAIN_AMP_M_INF_DB;

            clip->pGain         = NULL;
            clip->pFunc         = NULL;
            clip->pThreshold    = NULL;
            clip->pKnee         = NULL;
            clip->pClip[0]      = NULL;
            clip->pClip[1]      = NULL;
        }

        stereo_scissors::~stereo_scissors()
        {
            do_destroy();
        }

        void stereo_scissors::init(plug::IWrapper *wrapper, plug::IPort **ports)
        {
            // Call parent class for initialization
            Module::init(wrapper, ports);

            // Estimate the number of bytes to allocate
            const size_t buf_sz     = BUFFER_SIZE * sizeof(float);
            const size_t alloc      =
                buf_sz * 2 +            // vBuffer
                buf_sz * 2 +            // vRamp
                2 * (                   // number of channels
                    buf_sz +            // channel_t::vConvert
                    buf_sz +            // channel_t::vData
                    2 * buf_sz          // channel_t::vTemp
                );

            // Allocate memory-aligned data
            uint8_t *ptr            = alloc_aligned<uint8_t>(pData, alloc, OPTIMAL_ALIGN);
            if (ptr == NULL)
                return;

            // Initialize pointers to channels and temporary buffer
            vBuffer[0]              = advance_ptr_bytes<float>(ptr, buf_sz);
            vBuffer[1]              = advance_ptr_bytes<float>(ptr, buf_sz);
            vRamp[0]                = advance_ptr_bytes<float>(ptr, buf_sz);
            vRamp[1]                = advance_ptr_bytes<float>(ptr, buf_sz);

            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c     = &vChannels[i];

                c->vConvert             = advance_ptr_bytes<float>(ptr, buf_sz);
                c->vData                = advance_ptr_bytes<float>(ptr, buf_sz);
                c->vTemp[0]             = advance_ptr_bytes<float>(ptr, buf_sz);
                c->vTemp[1]             = advance_ptr_bytes<float>(ptr, buf_sz);
            }

            init_stage(&sLRProc);
            init_stage(&sMSProc);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
            {
                meters_t * const m  = &vMeters[i];

                for (size_t i=0; i<MTR_TOTAL; ++i)
                    m->vValues[i]       = 0.0f;

                if (m->sMLufs.init(2, dspu::bs::LUFS_MOMENTARY_PERIOD) != STATUS_OK)
                    return;
                if (m->sSLufs.init(2, dspu::bs::LUFS_SHORT_TERM_PERIOD) != STATUS_OK)
                    return;
                if (m->sLLufs.init(2, meta::stereo_scissors_metadata::LLUFS_TIME, dspu::bs::LUFS_MOMENTARY_PERIOD) != STATUS_OK)
                    return;
                if (m->sILufs.init(2, 0.0f, dspu::bs::LUFS_MOMENTARY_PERIOD) != STATUS_OK)
                    return;
                if (!m->sRMSMeter.init(2, dspu::bs::LUFS_MEASURE_PERIOD_MS))
                    return;
                if (!m->sTPMeter[0].init())
                    return;
                if (!m->sTPMeter[1].init())
                    return;

                m->sTPPeak.set_time(meta::stereo_scissors_metadata::PEAK_HOLD_TIME, meta::stereo_scissors_metadata::PEAK_RELEASE_TIME);

                m->sMLufs.set_period(dspu::bs::LUFS_MOMENTARY_PERIOD);
                m->sMLufs.set_weighting(dspu::bs::WEIGHT_K);
                m->sSLufs.set_period(dspu::bs::LUFS_SHORT_TERM_PERIOD);
                m->sSLufs.set_weighting(dspu::bs::WEIGHT_K);
                m->sLLufs.set_weighting(dspu::bs::WEIGHT_K);
                m->sLLufs.set_integration_period(meta::stereo_scissors_metadata::LLUFS_TIME);
                m->sILufs.set_weighting(dspu::bs::WEIGHT_K);

                m->sMLufs.set_active(0, true);
                m->sMLufs.set_active(1, true);
                m->sMLufs.set_designation(0, dspu::bs::CHANNEL_LEFT);
                m->sMLufs.set_designation(1, dspu::bs::CHANNEL_RIGHT);

                m->sSLufs.set_active(0, true);
                m->sSLufs.set_active(1, true);
                m->sSLufs.set_designation(0, dspu::bs::CHANNEL_LEFT);
                m->sSLufs.set_designation(1, dspu::bs::CHANNEL_RIGHT);

                m->sLLufs.set_active(0, true);
                m->sLLufs.set_active(1, true);
                m->sLLufs.set_designation(0, dspu::bs::CHANNEL_LEFT);
                m->sLLufs.set_designation(1, dspu::bs::CHANNEL_RIGHT);

                m->sILufs.set_active(0, true);
                m->sILufs.set_active(1, true);
                m->sILufs.set_designation(0, dspu::bs::CHANNEL_LEFT);
                m->sILufs.set_designation(1, dspu::bs::CHANNEL_RIGHT);
            }

            // Bind ports
            lsp_trace("Binding ports");
            size_t port_id      = 0;

            // Bind input audio ports
            for (size_t i=0; i<2; ++i)
                BIND_PORT(vChannels[i].pIn);

            // Bind output audio ports
            for (size_t i=0; i<2; ++i)
                BIND_PORT(vChannels[i].pOut);

            // Bind bypass
            BIND_PORT(pBypass);
            BIND_PORT(pInMode);
            BIND_PORT(pMonitoring);
            BIND_PORT(pMetering);
            BIND_PORT(pBoost);
            BIND_PORT(pResetLLufs);
            BIND_PORT(pResetILufs);

            // Bind processor-specific ports
            lsp_trace("Binding input clipper");
            bind_clipper(&sInClip, port_id, ports);
            lsp_trace("Binding LR stage");
            bind_stage(&sLRProc, port_id, ports);
            lsp_trace("Binding MS stage");
            bind_stage(&sMSProc, port_id, ports);
            lsp_trace("Binding output clipper");
            bind_clipper(&sOutClip, port_id, ports);

            // Bind metering ports
            lsp_trace("Binding Metering ports");

            SKIP_PORT("Goniometer history size");
            SKIP_PORT("Goniometer dots");
            SKIP_PORT("Show input goniometer");
            SKIP_PORT("Show output goniometer");
            SKIP_PORT("Show input meters");
            SKIP_PORT("Show output meters");
            BIND_PORT(pGonioScale);
            BIND_PORT(pGoniometer);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_CORRELATION]);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_PANORAMA]);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_MSBALANCE]);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_MLUFS]);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_SLUFS]);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_LLUFS]);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_ILUFS]);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_RMS]);
            for (size_t i=0; i<MTRP_TOTAL; ++i)
                BIND_PORT(vMeters[i].vPorts[MTR_TRUE_PEAK]);

            for (size_t i=0; i<2; ++i)
                BIND_PORT(vChannels[i].pLevelIn);
            for (size_t i=0; i<2; ++i)
                BIND_PORT(vChannels[i].pLevelOut);
        }

        void stereo_scissors::init_stage(stage_t *stage)
        {
            stage->sBypass[0].set_bypass(false);
            stage->sBypass[1].set_bypass(false);

            stage->sFilter[0].init(NULL);
            stage->sFilter[1].init(NULL);
        }

        void stereo_scissors::bind_stage(stage_t *stage, size_t & port_id, plug::IPort **ports)
        {
            BIND_PORT(stage->pOn);
            BIND_PORT(stage->pPhase);
            BIND_PORT(stage->pTrim[0]);
            BIND_PORT(stage->pTrim[1]);
            BIND_PORT(stage->pPreGain[0]);
            BIND_PORT(stage->pPreGain[1]);
            BIND_PORT(stage->pPreInvert[0]);
            BIND_PORT(stage->pPreInvert[1]);
            BIND_PORT(stage->pPan[0]);
            BIND_PORT(stage->pPan[1]);
            BIND_PORT(stage->pPreBalance);
            BIND_PORT(stage->pRotate);
            BIND_PORT(stage->pFilterOn);
            BIND_PORT(stage->pFilterSlope);
            BIND_PORT(stage->pFilterFreq);
            BIND_PORT(stage->pPostGain[0]);
            BIND_PORT(stage->pPostGain[1]);
            BIND_PORT(stage->pPostInvert[0]);
            BIND_PORT(stage->pPostInvert[1]);
            BIND_PORT(stage->pPostBalance);
            BIND_PORT(stage->pDelayShift);
            BIND_PORT(stage->pMeasure);
            BIND_PORT(stage->pMeasureLvl[0]);
            BIND_PORT(stage->pMeasureLvl[1]);
        }

        void stereo_scissors::bind_clipper(clipper_t *clip, size_t & port_id, plug::IPort **ports)
        {
            BIND_PORT(clip->pGain);
            BIND_PORT(clip->pFunc);
            BIND_PORT(clip->pThreshold);
            BIND_PORT(clip->pKnee);
            BIND_PORT(clip->pClip[0]);
            BIND_PORT(clip->pClip[1]);
        }

        void stereo_scissors::destroy()
        {
            Module::destroy();
            do_destroy();
        }

        void stereo_scissors::do_destroy()
        {
            // Destroy channels
            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c     = &vChannels[i];
                c->sBypass.destroy();
            }

            vBuffer[0]  = NULL;
            vBuffer[1]  = NULL;
            vRamp[0]    = NULL;
            vRamp[1]    = NULL;

            // Free previously allocated data chunk
            if (pData != NULL)
            {
                free_aligned(pData);
                pData       = NULL;
            }
        }

        void stereo_scissors::update_stage_sample_rate(stage_t *stage, long sr)
        {
            stage->sFilter[0].set_sample_rate(sr);
            stage->sFilter[1].set_sample_rate(sr);
        }

        void stereo_scissors::update_sample_rate(long sr)
        {
            const size_t max_delay      = dspu::millis_to_samples(sr, meta::stereo_scissors_metadata::DELAY_SHIFT_MAX);
            const size_t corr_period    = dspu::millis_to_samples(sr, meta::stereo_scissors_metadata::CORR_PERIOD);

            // Update sample rate for stage processing
            update_stage_sample_rate(&sLRProc, sr);
            update_stage_sample_rate(&sMSProc, sr);

            // Configure meters
            for (size_t i=0; i<MTRP_TOTAL; ++i)
            {
                meters_t * const m          = &vMeters[i];

                // Correlometer
                m->sCorr.init(corr_period);
                m->sCorr.set_period(corr_period);
                m->sCorr.clear();

                // Panometer
                m->sPanometer.init(corr_period);
                m->sPanometer.set_period(corr_period);
                m->sPanometer.set_pan_law(dspu::PAN_LAW_EQUAL_POWER);
                m->sPanometer.set_default_pan(0.5f);
                m->sPanometer.clear();

                // Mid/Side balance meter
                m->sMSBalance.init(corr_period);
                m->sMSBalance.set_period(corr_period);
                m->sMSBalance.set_pan_law(dspu::PAN_LAW_LINEAR);
                m->sMSBalance.set_default_pan(0.0f);
                m->sMSBalance.clear();

                // LUFS meters
                m->sMLufs.set_sample_rate(sr);
                m->sSLufs.set_sample_rate(sr);
                m->sLLufs.set_sample_rate(sr);
                m->sILufs.set_sample_rate(sr);

                // RMS and Peak meters
                m->sRMSMeter.set_sample_rate(sr);
                m->sTPMeter[0].set_sample_rate(sr);
                m->sTPMeter[1].set_sample_rate(sr);
                m->sTPPeak.set_sample_rate(sr);
            }

            // Update sample rate for the bypass processors
            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c     = &vChannels[i];
                c->sBypass.init(sr);

                sLRProc.sBypass[i].init(sr);
                sLRProc.sDelay[i].init(max_delay);
                sLRProc.sDelay[i].set_delay(sLRProc.sNew.fDelay[i]);

                sMSProc.sBypass[i].init(sr);
                sMSProc.sDelay[i].init(max_delay);
                sMSProc.sDelay[i].set_delay(sMSProc.sNew.fDelay[i]);
            }
        }

        dspu::filter_type_t stereo_scissors::decode_filter_type(uint8_t slope, bool allpass)
        {
            switch (slope)
            {
                case FSLOPE_OFF:
                    break;
                case FSLOPE_6DBO:
                    return (allpass) ? dspu::FLT_AMPLIFIER : dspu::FLT_BT_RLC_HIPASS;
                case FSLOPE_12DBO:
                case FSLOPE_18DBO:
                    return (allpass) ? dspu::FLT_BT_RLC_ALLPASS : dspu::FLT_BT_RLC_HIPASS;
                default:
                    return (allpass) ? dspu::FLT_BT_LRX_ALLPASS : dspu::FLT_BT_LRX_HIPASS;
            }
            return dspu::FLT_NONE;
        }

        uint32_t stereo_scissors::decode_filter_slope(uint32_t slope, bool allpass)
        {
            switch (slope)
            {
                case FSLOPE_OFF:
                    return 0;
                case FSLOPE_6DBO:
                    return 1;                               // For 6 dB/octave slope should be 1
                case FSLOPE_12DBO:
                    return (allpass) ? 1 : 2;
                case FSLOPE_18DBO:
                    return (allpass) ? 2 : 3;               // for 18 dB/octave slope should be 3
                default:
                    break;
            }

            return uint32_t(slope - FSLOPE_24DBO + 1);      // For 24 dB/octave slope should be 1
        }

        float stereo_scissors::decode_filter_gain(uint32_t slope, bool allpass)
        {
            return ((allpass) || (slope != FSLOPE_12DBO)) ? GAIN_AMP_0_DB : -GAIN_AMP_0_DB;
        }

        float stereo_scissors::decode_filter_quality(uint32_t slope)
        {
            return (slope == FSLOPE_18DBO) ? 1.0f : 0.0f;
        }

        void stereo_scissors::update_stage_settings(stage_t *stage, bool mid_side)
        {
            const float bypass          =  stage->pOn->value() < 0.5f;
            const float in_phase        = (stage->pPhase->value() >= 0.5f) ? -1.0f : 1.0f;
            const float in_phase0       = (stage->pPreInvert[0]->value() >= 0.5f) ? -1.0f : 1.0f;
            const float in_phase1       = (stage->pPreInvert[1]->value() >= 0.5f) ? -1.0f : 1.0f;
            const float rotate          = stage->pRotate->value();

            const float out_phase0      = (stage->pPostInvert[0]->value() >= 0.5f) ? -1.0f : 1.0f;
            const float out_phase1      = (stage->pPostInvert[1]->value() >= 0.5f) ? -1.0f : 1.0f;
            const float pre_balance     = stage->pPreBalance->value() * 0.01f;
            const float post_balance    = stage->pPostBalance->value() * 0.01f;
            const float delay           = dspu::millis_to_samples(fSampleRate, stage->pDelayShift->value());
            const bool filter_on        = stage->pFilterOn->value() >= 0.5f;

            stage->nMeasure             = uint8_t(stage->pMeasure->value());

            stage->sBypass[0].set_bypass(bypass);
            stage->sBypass[1].set_bypass(bypass);

            stage_param_t * const np    = &stage->sNew;
            stage_param_t * const op    = &stage->sOld;

            np->fTrim[0]                = dspu::db_to_gain(stage->pTrim[0]->value());
            np->fTrim[1]                = dspu::db_to_gain(stage->pTrim[1]->value());
            np->fPreGain[0]             = stage->pPreGain[0]->value() * in_phase * in_phase0;
            np->fPreGain[1]             = stage->pPreGain[1]->value() * in_phase * in_phase1;
            np->fPan[0]                 = (100.0f - stage->pPan[0]->value()) * 0.005f;
            np->fPan[1]                 = (100.0f - stage->pPan[1]->value()) * 0.005f;
            np->fPostGain[0]            = stage->pPostGain[0]->value() * out_phase0;
            np->fPostGain[1]            = stage->pPostGain[1]->value() * out_phase1;
            np->fDelay[0]               = lsp_max(delay, 0.0f);
            np->fDelay[1]               = lsp_max(-delay, 0.0f);
            np->fPreBalance             = pre_balance;
            np->fPostBalance            = post_balance;
            np->fFilterFreq             = stage->pFilterFreq->value();
            np->nFilterSlope            = (filter_on) ? uint8_t(stage->pFilterSlope->value()) + 1 : FSLOPE_OFF;

            // Detect jumps
            constexpr float rot_range   = meta::stereo_scissors_metadata::ROTATE_MAX - meta::stereo_scissors_metadata::ROTATE_MIN;
            const float rot_delta       = rotate - op->fRotate;
            if (fabsf(rot_delta) >= rot_range * 0.875f)
            {
                // Jump: low -> high
                const float short_delta     = (rot_delta > 0.0f) ? rot_delta - rot_range : rot_delta + rot_range;
                np->fRotate                 = rotate;
                op->fRotate                 = rotate - short_delta;
            }
            else
                np->fRotate                 = rotate;

            // Rotation changed?
            if (np->fRotate != op->fRotate)
            {
                const float angle       = np->fRotate * TO_RADIANS;
                np->fRotateCos          = cosf(angle);
                np->fRotateSin          = sinf(angle);
            }

            // Filter settings changed?
            if (np->nFilterSlope != op->nFilterSlope)
            {
                op->fFilterFreq         = np->fFilterFreq;
                op->nFilterSlope        = np->nFilterSlope;
                stage->sFilter[0].clear();
                stage->sFilter[1].clear();

                dspu::filter_params_t fp;
                fp.fFreq                = np->fFilterFreq;
                fp.fFreq2               = np->fFilterFreq;
                fp.fQuality             = decode_filter_quality(np->nFilterSlope);

                // Filter 0: Left/Mid
                fp.nType                = decode_filter_type(np->nFilterSlope, mid_side);
                fp.nSlope               = decode_filter_slope(np->nFilterSlope, mid_side);
                fp.fGain                = decode_filter_gain(np->nFilterSlope, mid_side);
                stage->sFilter[0].update(&fp);

                // Filter 1: Right/Side
                fp.nType                = decode_filter_type(np->nFilterSlope, false);
                fp.nSlope               = decode_filter_slope(np->nFilterSlope, false);
                fp.fGain                = decode_filter_gain(np->nFilterSlope, false);
                stage->sFilter[1].update(&fp);
            }
        }

        void stereo_scissors::update_clip_settings(clipper_t *clip, float pre_gain, float post_gain)
        {
            const float reduce          = dspu::db_to_gain(clip->pThreshold->value());
            const float knee            = lsp_min(dspu::db_to_gain(clip->pKnee->value()), 0.999f);
            const float non_knee        = GAIN_AMP_0_DB - knee;

            clip->fPreGainNew           = pre_gain * clip->pGain->value();
            clip->fPostGainNew          = post_gain;
            clip->fThreshold            = 1.0f / reduce;
            clip->fReduce               = reduce;
            clip->fKnee                 = knee;
            clip->fScaling              = 1.0f / non_knee;
            clip->hFunc                 = vSigmoidFunctions[size_t(clip->pFunc->value())];
        }

        void stereo_scissors::update_settings()
        {
            const bool bypass       = pBypass->value() >= 0.5f;
            const bool rst_llufs    = pResetLLufs->value() >= 0.5f;
            const bool rst_ilufs    = pResetILufs->value() >= 0.5f;
            const float boost       = dspu::db_to_gain(pBoost->value());

            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c     = &vChannels[i];
                c->sBypass.set_bypass(bypass);
            }

            update_clip_settings(&sInClip, boost, GAIN_AMP_0_DB);
            update_clip_settings(&sOutClip, GAIN_AMP_0_DB, 1.0f / boost);
            update_stage_settings(&sLRProc, false);
            update_stage_settings(&sMSProc, true);

            // Update goniometer settings
            nGonioPeriod        = dspu::hz_to_samples(fSampleRate, meta::stereo_scissors_metadata::GONIO_REFRESH_RATE);
            fGonioScale         = dspu::db_to_gain(pGonioScale->value());
            nInMode             = uint8_t(pInMode->value());
            nMonitoring         = uint8_t(pMonitoring->value());
            nMetering           = uint8_t(pMetering->value());

            // Update meters
            for (size_t i=0; i<MTRP_TOTAL; ++i)
            {
                meters_t * const m = &vMeters[i];

                if (rst_llufs)
                    m->sLLufs.clear();
                if (rst_ilufs)
                    m->sILufs.clear();
            }
        }

        void stereo_scissors::bind_buffers()
        {
            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c     = &vChannels[i];
                c->vIn                  = c->pIn->buffer<float>();
                c->vOut                 = c->pOut->buffer<float>();
            }
        }

        void stereo_scissors::advance_buffers(size_t samples)
        {
            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c     = &vChannels[i];
                c->vIn                 += samples;
                c->vOut                += samples;
            }
        }

        void stereo_scissors::measure_levels(stage_t *stage, const float *a, const float *b, measure_t measure, size_t samples)
        {
            if (stage->nMeasure != measure)
                return;

            const float a_max       = dsp::abs_max(a, samples);
            const float b_max       = dsp::abs_max(b, samples);

            stage->vMeasure[0]      = lsp_max(stage->vMeasure[0], a_max);
            stage->vMeasure[1]      = lsp_max(stage->vMeasure[1], b_max);
        }

        void stereo_scissors::process_filters(stage_t *stage, float *a, float *b, size_t offset, size_t total, size_t samples)
        {
            // Nothing to process?
            if (stage->sNew.nFilterSlope == FSLOPE_OFF)
                return;

            // Check that frequency of the filter did not change
            const float old_freq        = stage->sOld.fFilterFreq;
            const float new_freq        = stage->sNew.fFilterFreq;
            if (old_freq == new_freq)
            {
                stage->sFilter[0].process(a, a, samples);
                stage->sFilter[1].process(b, b, samples);
                return;
            }

            // Frequency has changed, need to smooth
            dspu::filter_params_t fp;
            const float den   = 1.0f / total;

            for (size_t f=0; f<2; ++f)
            {
                dspu::Filter * const xf     = &stage->sFilter[f];
                float *buf                  = (f == 0) ? a : b;
                xf->get_params(&fp);
                const float delta_freq      = logf(new_freq / old_freq);

                // In smooth mode, we need to update filter parameters for each sample
                for (size_t i=0; i<samples; )
                {
                    const size_t count          = lsp_min(samples - i, EQ_SMOOTH_STEP);
                    const float k               = float(offset + i) * den;

                    // Tune the filter
                    fp.fFreq                    = old_freq * expf(delta_freq * k);
                    xf->update(&fp);
                    xf->process(&buf[i], &buf[i], count);

                    i                          += count;
                }
            }
        }

        void stereo_scissors::process_stage(
            stage_t *stage,
            float **ins, float **outs,
            size_t offset, size_t total, size_t samples)
        {
            float * src_a           = ins[0];
            float * src_b           = ins[1];
            float * dst_a           = vChannels[0].vTemp[0];
            float * dst_b           = vChannels[1].vTemp[0];
            int temp                = 1;

            // Function to swap buffers between vTemp[0] and vTemp[1]
            auto swap_buffers       = [&]() {
                src_a                   = dst_a;
                src_b                   = dst_b;
                dst_a                   = vChannels[0].vTemp[temp];
                dst_b                   = vChannels[1].vTemp[temp];
                temp                   ^= 1;
            };

            stage_param_t * const pold = &stage->sOld;
            stage_param_t * const pnew = &stage->sNew;

            // Apply trim at input
            {
                if (pnew->fTrim[0] != pold->fTrim[0])
                {
                    dsp::lin_inter_mul3(
                        dst_a, src_a,
                        0.0f, pold->fTrim[0],
                        total, pnew->fTrim[0],
                        offset, samples);
                    src_a       = dst_a;
                }
                else if (pnew->fTrim[0] != GAIN_AMP_0_DB)
                {
                    dsp::mul_k3(dst_a, src_a, pnew->fTrim[0], samples);
                    src_a       = dst_a;
                }

                if (pnew->fTrim[1] != pold->fTrim[1])
                {
                    dsp::lin_inter_mul3(
                        dst_b, src_b,
                        0.0f, pold->fTrim[1],
                        total, pnew->fTrim[1],
                        offset, samples);
                    src_b       = dst_b;
                }
                else if (pnew->fTrim[1] != GAIN_AMP_0_DB)
                {
                    dsp::mul_k3(dst_b, src_b, pnew->fTrim[1], samples);
                    src_b       = dst_b;
                }
            }

            // Apply pre-gain
            {
                if (pold->fPreGain[0] != pnew->fPreGain[0])
                    dsp::lin_inter_mul3(
                        dst_a, src_a,
                        0.0f, pold->fPreGain[0],
                        total, pnew->fPreGain[0],
                        offset, samples);
                else
                    dsp::mul_k3(dst_a, src_a, pnew->fPreGain[0], samples);

                if (pold->fPreGain[1] != pnew->fPreGain[1])
                    dsp::lin_inter_mul3(
                        dst_b, src_b,
                        0.0f, pold->fPreGain[1],
                        total, pnew->fPreGain[1],
                        offset, samples);
                else
                    dsp::mul_k3(dst_b, src_b, pnew->fPreGain[1], samples);

                measure_levels(stage, dst_a, dst_b, M_PRE_GAIN, samples);
            }

            // Apply pre-panning
            {
                swap_buffers();

                // Channel A
                if (pold->fPan[0] != pnew->fPan[0])
                {
                    dsp::lin_inter_mul3(
                        dst_a, src_a,
                        0.0f, pold->fPan[0],
                        total, pnew->fPan[0],
                        offset, samples);
                    dsp::lin_inter_mul3(
                        dst_b, src_a,
                        0.0f, 1.0f - pold->fPan[0],
                        total, 1.0f - pnew->fPan[0],
                        offset, samples);
                }
                else
                {
                    dsp::mul_k3(dst_a, src_a, pnew->fPan[0], samples);
                    dsp::mul_k3(dst_b, src_a, 1.0f - pnew->fPan[0], samples);
                }

                // Channel B
                if (pold->fPan[1] != pnew->fPan[1])
                {
                    dsp::lin_inter_fmadd2(
                        dst_a, src_b,
                        0.0f, pold->fPan[1],
                        total, pnew->fPan[1],
                        offset, samples);
                    dsp::lin_inter_fmadd2(
                        dst_b, src_b,
                        0.0f, 1.0f - pold->fPan[1],
                        total, 1.0f - pnew->fPan[1],
                        offset, samples);
                }
                else
                {
                    dsp::fmadd_k3(dst_a, src_b, pnew->fPan[1], samples);
                    dsp::fmadd_k3(dst_b, src_b, 1.0f - pnew->fPan[1], samples);
                }

                measure_levels(stage, dst_a, dst_b, M_PANNING, samples);
            }

            // Apply Pre-Balancing, in-place, no need to swap buffers
            {
                if (pold->fPreBalance != pnew->fPreBalance)
                {
                    dsp::lin_inter_mul2(
                        dst_a,
                        0.0f, 1.0f - pold->fPreBalance,
                        total, 1.0f - pnew->fPreBalance,
                        offset, samples);
                    dsp::lin_inter_mul2(
                        dst_b,
                        0.0f, 1.0f + pold->fPreBalance,
                        total, 1.0f + pnew->fPreBalance,
                        offset, samples);
                }
                else
                {
                    dsp::mul_k2(dst_a, 1.0f - pnew->fPreBalance, samples);
                    dsp::mul_k2(dst_b, 1.0f + pnew->fPreBalance, samples);
                }

                measure_levels(stage, dst_a, dst_b, M_PRE_BALANCE, samples);
            }

            // Apply rotation
            {
                swap_buffers();

                if (pold->fRotate != pnew->fRotate)
                {
                    float * const ramp_cos  = vRamp[0];
                    float * const ramp_sin  = vRamp[1];

                    // Compute sine/cosine ramping interpolation
                    dsp::lin_inter_set(
                        ramp_sin,
                        0.0f, pold->fRotate * TO_RADIANS,
                        total, pnew->fRotate * TO_RADIANS,
                        offset, samples);

                    dsp::cosf2(ramp_cos, ramp_sin, samples);
                    dsp::sinf1(ramp_sin, samples);

                    // Apply transformation
                    dsp::mul3(dst_a, src_a, ramp_cos, samples);
                    dsp::fmsub3(dst_a, src_b, ramp_sin, samples);
                    dsp::mul3(dst_b, src_a, ramp_sin, samples);
                    dsp::fmadd3(dst_b, src_b, ramp_cos, samples);
                }
                else
                {
                    dsp::mix_copy2(dst_a, src_a, src_b, pnew->fRotateCos, -pnew->fRotateSin, samples);
                    dsp::mix_copy2(dst_b, src_a, src_b, pnew->fRotateSin, pnew->fRotateCos, samples);
                }

                measure_levels(stage, dst_a, dst_b, M_ROTATION, samples);
            }

            // Apply filters, in-place, no need to swap buffers
            {
                process_filters(stage, dst_a, dst_b, offset, total, samples);
                measure_levels(stage, dst_a, dst_b, M_FILTER, samples);
            }

            // Apply post-gain, in-place, no need to swap buffers
            {
                if (pold->fPostGain[0] != pnew->fPostGain[0])
                    dsp::lin_inter_mul2(
                        dst_a,
                        0.0f, pold->fPostGain[0],
                        total, pnew->fPostGain[0],
                        offset, samples);
                else
                    dsp::mul_k2(dst_a, pnew->fPostGain[0], samples);

                if (pold->fPostGain[1] != pnew->fPostGain[1])
                    dsp::lin_inter_mul2(
                        dst_b,
                        0.0f, pold->fPostGain[1],
                        total, pnew->fPostGain[1],
                        offset, samples);
                else
                    dsp::mul_k2(dst_b, pnew->fPostGain[1], samples);

                measure_levels(stage, dst_a, dst_b, M_POST_GAIN, samples);
            }

            // Apply post balance, in-place, no need to swap buffers
            {
                if (pold->fPostBalance != pnew->fPostBalance)
                {
                    dsp::lin_inter_mul2(
                        dst_a,
                        0.0f, 1.0f - pold->fPostBalance,
                        total, 1.0f - pnew->fPostBalance,
                        offset, samples);
                    dsp::lin_inter_mul2(
                        dst_b,
                        0.0f, 1.0f + pold->fPostBalance,
                        total, 1.0f + pnew->fPostBalance,
                        offset, samples);
                }
                else
                {
                    dsp::mul_k2(dst_a, 1.0f - pnew->fPostBalance, samples);
                    dsp::mul_k2(dst_b, 1.0f + pnew->fPostBalance, samples);
                }

                measure_levels(stage, dst_a, dst_b, M_POST_BALANCE, samples);
            }

            // Apply delay, do in-place, no need to swap buffers
            {
                if ((pnew->fDelay[0] != pold->fDelay[0]) ||
                    (pnew->fDelay[1] != pold->fDelay[1]))
                {
                    const float k           = float(offset + samples) / float(total);
                    const float delay_a     = pnew->fDelay[0] * k + pold->fDelay[0] * (1.0f - k);
                    const float delay_b     = pnew->fDelay[1] * k + pold->fDelay[1] * (1.0f - k);

                    stage->sDelay[0].process_ramping(dst_a, dst_a, delay_a, samples);
                    stage->sDelay[1].process_ramping(dst_b, dst_b, delay_b, samples);
                }
                else
                {
                    stage->sDelay[0].set_delay(pnew->fDelay[0]);
                    stage->sDelay[1].set_delay(pnew->fDelay[1]);
                    stage->sDelay[0].process(dst_a, dst_a, samples);
                    stage->sDelay[1].process(dst_b, dst_b, samples);
                }
                measure_levels(stage, dst_a, dst_b, M_DELAY, samples);
            }

            // Apply post-trimming
            {
                float * const ramp      = vRamp[0];

                if (pnew->fTrim[0] != pold->fTrim[0])
                {
                    dsp::lin_inter_set(
                        ramp,
                        0.0f, pold->fTrim[0],
                        total, pnew->fTrim[0],
                        offset, samples);
                    dsp::rdiv_k2(ramp, GAIN_AMP_0_DB, samples);
                    dsp::mul2(dst_a, ramp, samples);
                }
                else if (pnew->fTrim[0] != GAIN_AMP_0_DB)
                    dsp::mul_k2(dst_a, GAIN_AMP_0_DB / pnew->fTrim[0], samples);

                if (pnew->fTrim[1] != pold->fTrim[1])
                {
                    dsp::lin_inter_set(
                        ramp,
                        0.0f, pold->fTrim[1],
                        total, pnew->fTrim[1],
                        offset, samples);
                    dsp::rdiv_k2(ramp, GAIN_AMP_0_DB, samples);
                    dsp::mul2(dst_b, ramp, samples);
                }
                else if (pnew->fTrim[1] != GAIN_AMP_0_DB)
                    dsp::mul_k2(dst_b, GAIN_AMP_0_DB / pnew->fTrim[1], samples);
            }

            // Apply bypass
            stage->sBypass[0].process(outs[0], ins[0], dst_a, samples);
            stage->sBypass[1].process(outs[1], ins[1], dst_b, samples);
        }

        void stereo_scissors::reset_meters()
        {
            sInClip.fLevel[0]       = GAIN_AMP_M_INF_DB;
            sInClip.fLevel[1]       = GAIN_AMP_M_INF_DB;

            sOutClip.fLevel[0]      = GAIN_AMP_M_INF_DB;
            sOutClip.fLevel[1]      = GAIN_AMP_M_INF_DB;

            sLRProc.vMeasure[0]     = GAIN_AMP_M_INF_DB;
            sLRProc.vMeasure[1]     = GAIN_AMP_M_INF_DB;

            sMSProc.vMeasure[0]     = GAIN_AMP_M_INF_DB;
            sMSProc.vMeasure[1]     = GAIN_AMP_M_INF_DB;

            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c             = &vChannels[i];
                c->fLevelIn                     = GAIN_AMP_M_INF_DB;
                c->fLevelOut                    = GAIN_AMP_M_INF_DB;
            }

            for (size_t i=0; i<MTRP_TOTAL; ++i)
            {
                meters_t * const m              = &vMeters[i];

                m->vValues[MTR_CORRELATION]     = 0.0f;
                m->vValues[MTR_PANORAMA]        = 0.0f;
                m->vValues[MTR_MSBALANCE]       = 0.0f;
                m->vValues[MTR_MLUFS]           = GAIN_AMP_M_INF_DB;
                m->vValues[MTR_SLUFS]           = GAIN_AMP_M_INF_DB;
                m->vValues[MTR_LLUFS]           = GAIN_AMP_M_INF_DB;
                m->vValues[MTR_ILUFS]           = GAIN_AMP_M_INF_DB;
                m->vValues[MTR_RMS]             = GAIN_AMP_M_INF_DB;
                m->vValues[MTR_TRUE_PEAK]       = GAIN_AMP_M_INF_DB;
            }
        }

        void stereo_scissors::output_meters()
        {
            sInClip.pClip[0]->set_value(clip_reduction(&sInClip, sInClip.fLevel[0]));
            sInClip.pClip[1]->set_value(clip_reduction(&sInClip, sInClip.fLevel[1]));

            sOutClip.pClip[0]->set_value(clip_reduction(&sOutClip, sOutClip.fLevel[0]));
            sOutClip.pClip[1]->set_value(clip_reduction(&sOutClip, sOutClip.fLevel[1]));

            sLRProc.pMeasureLvl[0]->set_value(sLRProc.vMeasure[0]);
            sLRProc.pMeasureLvl[1]->set_value(sLRProc.vMeasure[1]);

            sMSProc.pMeasureLvl[0]->set_value(sMSProc.vMeasure[0]);
            sMSProc.pMeasureLvl[1]->set_value(sMSProc.vMeasure[1]);

            for (size_t i=0; i<2; ++i)
            {
                channel_t * const c             = &vChannels[i];

                c->pLevelIn->set_value(c->fLevelIn);
                c->pLevelOut->set_value(c->fLevelOut);
            }

            for (size_t i=0; i<MTRP_TOTAL; ++i)
            {
                meters_t * const m              = &vMeters[i];

                m->vPorts[MTR_CORRELATION]->set_value(m->vValues[MTR_CORRELATION] * 100.0f);
                m->vPorts[MTR_PANORAMA]->set_value((m->vValues[MTR_PANORAMA] - 0.5f) * 200.0f);
                m->vPorts[MTR_MSBALANCE]->set_value((m->vValues[MTR_MSBALANCE] - 0.5f) * 200.0f);
                m->vPorts[MTR_MLUFS]->set_value(m->vValues[MTR_MLUFS]);
                m->vPorts[MTR_SLUFS]->set_value(m->vValues[MTR_SLUFS]);
                m->vPorts[MTR_LLUFS]->set_value(m->vValues[MTR_LLUFS]);
                m->vPorts[MTR_ILUFS]->set_value(m->vValues[MTR_ILUFS]);
                m->vPorts[MTR_RMS]->set_value(m->vValues[MTR_RMS]);
                m->vPorts[MTR_TRUE_PEAK]->set_value(m->vValues[MTR_TRUE_PEAK]);
            }
        }

        void stereo_scissors::process_goniometer(float **ins, float **outs, size_t samples)
        {
            // Check that stream is present
            if (pGoniometer == NULL)
                return;
            plug::stream_t * const stream   = pGoniometer->buffer<plug::stream_t>();
            if (stream == NULL)
                return;

            float *const mid                = vBuffer[0];
            float *const side               = vBuffer[1];

            for (size_t offset=0; offset < samples; )
            {
                const size_t count  = stream->add_frame(samples - offset);     // Add a frame

                // Form the strobe signal
                dsp::fill_zero(mid, count);

                for (size_t i=0; i < count; )
                {
                    if (nGonioStrobe == 0)
                    {
                        mid[i]                  = 1.0f;
                        nGonioStrobe            = nGonioPeriod;
                    }

                    const size_t advance    = lsp_min(count - i, nGonioStrobe);
                    nGonioStrobe           -= advance;
                    i                      += advance;
                }
                stream->write_frame(0, mid, 0, count);

                // Perform analysis of the input signal
                dsp::lr_to_ms(mid, side, &ins[0][offset], &ins[1][offset], count);
                if (fGonioScale != GAIN_AMP_0_DB)
                {
                    dsp::mul_k2(mid, fGonioScale, count);
                    dsp::mul_k2(side, fGonioScale, count);
                }
                stream->write_frame(1, side, 0, count);
                stream->write_frame(2, mid, 0, count);

                // Perform analysis of the output signal
                dsp::lr_to_ms(mid, side, &outs[0][offset], &outs[1][offset], count);
                if (fGonioScale != GAIN_AMP_0_DB)
                {
                    dsp::mul_k2(mid, fGonioScale, count);
                    dsp::mul_k2(side, fGonioScale, count);
                }
                stream->write_frame(3, side, 0, count);
                stream->write_frame(4, mid, 0, count);

                // Commit frame
                stream->commit_frame();
                offset         += count;
            }
        }

        float stereo_scissors::update_correlation(float value, dspu::Correlometer & corr, const float *a, const float *b, size_t samples)
        {
            float c_min             = 0.0f;
            float c_max             = 0.0f;
            corr.process(vBuffer[0], a, b, samples);
            dsp::minmax(vBuffer[0], samples, &c_min, &c_max);
            c_max                   = (fabs(c_min) > fabs(c_max)) ? c_min : c_max;

            return (fabs(value) < fabs(c_max)) ? c_max : value;
        }

        float stereo_scissors::clip_reduction(clipper_t *clip, float sample)
        {
            const float thresh      = clip->fThreshold;
            const float reduce      = clip->fReduce;
            const float knee        = clip->fKnee;
            const float non_knee    = GAIN_AMP_0_DB - knee;
            float s                 = sample * thresh;
            if (s > knee)
            {
                s                       = (s - knee) * clip->fScaling;
                return (clip->hFunc(s) * non_knee + knee) * reduce / sample;
            }

            return GAIN_AMP_0_DB;
        }

        void stereo_scissors::clip_channel(clipper_t *clip, float *out, const float *in, size_t samples)
        {
            const float thresh      = clip->fThreshold;
            const float reduce      = clip->fReduce;
            const float knee        = clip->fKnee;
            const float non_knee    = GAIN_AMP_0_DB - knee;
            const float scaling     = clip->fScaling;
            const dspu::sigmoid::function_t func = clip->hFunc;

            for (size_t i=0; i<samples; ++i)
            {
                const float sample      = in[i];
                float s                 = sample * thresh;
                if (s > knee)
                {
                    s                       = (s - knee) * scaling;
                    out[i]                  = (func(s) * non_knee + knee) * reduce;
                }
                else if (s < -knee)
                {
                    s                       = (s + knee) * scaling;
                    out[i]                  = (func(s) * non_knee - knee) * reduce;
                }
                else
                    out[i]                  = sample;
            }
        }

        bool stereo_scissors::process_clipper(clipper_t *clip, float **ins, float **outs, size_t offset, size_t total, size_t samples)
        {
            if ((clip->fPreGainNew == clip->fPreGainNew) &&
                (clip->fPreGainNew == GAIN_AMP_0_DB) &&
                (clip->fPostGainNew == clip->fPostGainNew) &&
                (clip->fPostGainNew == GAIN_AMP_0_DB) &&
                (clip->hFunc == NULL))
                return false;

            float *src[2];
            src[0]                  = ins[0];
            src[1]                  = ins[1];

            // Apply input gain
            if (clip->fPreGainNew != clip->fPreGainOld)
            {
                dsp::lin_inter_mul3(
                    outs[0], src[0],
                    0.0f, clip->fPreGainOld,
                    total, clip->fPreGainNew,
                    offset, samples);
                dsp::lin_inter_mul3(
                    outs[1], src[1],
                    0.0f, clip->fPreGainOld,
                    total, clip->fPreGainNew,
                    offset, samples);

                src[0]                  = outs[0];
                src[1]                  = outs[1];
            }
            else if (clip->fPreGainNew != GAIN_AMP_0_DB)
            {
                dsp::mul_k3(outs[0], src[0], clip->fPreGainNew, samples);
                dsp::mul_k3(outs[1], src[1], clip->fPreGainNew, samples);

                src[0]                  = outs[0];
                src[1]                  = outs[1];
            }

            // Apply clipping
            if (clip->hFunc != NULL)
            {
                const float in_lvl_a    = dsp::abs_max(src[0], samples);
                clip_channel(clip, outs[0], src[0], samples);

                const float in_lvl_b    = dsp::abs_max(src[1], samples);
                clip_channel(clip, outs[1], src[1], samples);

                clip->fLevel[0]         = lsp_max(clip->fLevel[0], in_lvl_a);
                clip->fLevel[1]         = lsp_max(clip->fLevel[1], in_lvl_b);

                src[0]                  = outs[0];
                src[1]                  = outs[1];
            }

            // Apply output gain
            if (clip->fPostGainNew != clip->fPostGainOld)
            {
                dsp::lin_inter_mul3(
                    outs[0], src[0],
                    0.0f, clip->fPostGainOld,
                    total, clip->fPostGainNew,
                    offset, samples);
                dsp::lin_inter_mul3(
                    outs[1], src[1],
                    0.0f, clip->fPostGainOld,
                    total, clip->fPostGainNew,
                    offset, samples);
            }
            else if (clip->fPostGainNew != GAIN_AMP_0_DB)
            {
                dsp::mul_k3(outs[0], src[0], clip->fPostGainNew, samples);
                dsp::mul_k3(outs[1], src[1], clip->fPostGainNew, samples);
            }

            return true;
        }

        bool stereo_scissors::apply_input(float **outs, float **ins, size_t samples)
        {
            switch (nInMode)
            {
                case INP_STEREO:
                    break;
                case INP_MID_SIDE:
                    dsp::ms_to_lr(outs[0], outs[1], ins[0], ins[1], samples);
                    return true;
                case INP_SIDE_MID:
                    dsp::ms_to_lr(outs[1], outs[0], ins[0], ins[1], samples);
                    return true;
            }

            return false;
        }

        void stereo_scissors::apply_monitoring(float **bufs, size_t samples)
        {
            switch (nMonitoring)
            {
                case MON_STEREO:
                    break;
                case MON_INVERSE_STEREO:
                    lsp::swap(bufs[0], bufs[1]);
                    break;
                case MON_MONO:
                    dsp::lr_to_mid(bufs[0], bufs[0], bufs[1], samples);
                    dsp::copy(bufs[1], bufs[0], samples);
                    break;
                case MON_SIDE:
                    dsp::lr_to_side(bufs[0], bufs[0], bufs[1], samples);
                    dsp::copy(bufs[1], bufs[0], samples);
                    break;
                case MON_SIDES:
                    dsp::lr_to_side(bufs[0], bufs[0], bufs[1], samples);
                    dsp::mul_k3(bufs[1], bufs[0], -1.0f, samples);
                    break;
                case MON_MID_SIDE:
                    dsp::lr_to_ms(bufs[0], bufs[1], bufs[0], bufs[1], samples);
                    break;
                case MON_SIDE_MID:
                    dsp::lr_to_ms(bufs[1], bufs[0], bufs[0], bufs[1], samples);
                    break;
                case MON_LEFT:
                    bufs[1]     = bufs[0];
                    break;
                case MON_LEFT_ONLY:
                    dsp::fill_zero(bufs[1], samples);
                    break;
                case MON_RIGHT_ONLY:
                    dsp::fill_zero(bufs[0], samples);
                    break;
                case MON_RIGHT:
                    bufs[0]     = bufs[1];
                    break;
                default:
                    break;
            }
        }

        inline float stereo_scissors::sign_min(float a, float b)
        {
            return (fabsf(a) < fabsf(b)) ? a : b;
        }

        inline float stereo_scissors::sign_max(float a, float b)
        {
            return (fabsf(a) < fabsf(b)) ? b : a;
        }

        void stereo_scissors::process_meters(meters_t *m, const float *a, const float *b, size_t samples)
        {
            float * const tmp_a             = vBuffer[0];
            float * const tmp_b             = vBuffer[1];
            const float * vin[2];
            vin[0]                          = a;
            vin[1]                          = b;
            float c_min                     = 0;
            float c_max                     = 0;

            // Correlation
            m->sCorr.process(tmp_a, a, b, samples);
            dsp::minmax(tmp_a, samples, &c_min, &c_max);
            c_max                           = sign_max(c_min, c_max);
            m->vValues[MTR_CORRELATION]     = sign_max(m->vValues[MTR_CORRELATION], c_max);

            // Panorama
            m->sPanometer.process(tmp_a, a, b, samples);
            dsp::minmax(tmp_a, samples, &c_min, &c_max);
            c_max                           = lsp_max(c_min, c_max);
            m->vValues[MTR_PANORAMA]        = lsp_max(m->vValues[MTR_PANORAMA], c_max);

            // Compute Momentary LUFS value
            m->sMLufs.bind(0, NULL, a, 0);
            m->sMLufs.bind(1, NULL, b, 0);
            m->sMLufs.process(tmp_a, samples, dspu::bs::DBFS_TO_LUFS_SHIFT_GAIN);
            c_max                           = dsp::max(tmp_a, samples);
            m->vValues[MTR_MLUFS]           = lsp_max(m->vValues[MTR_MLUFS], c_max);

            // Compute Short-term LUFS value
            m->sSLufs.bind(0, NULL, a, 0);
            m->sSLufs.bind(1, NULL, b, 0);
            m->sSLufs.process(NULL, samples, dspu::bs::DBFS_TO_LUFS_SHIFT_GAIN);
            c_max                           = dsp::max(tmp_a, samples);
            m->vValues[MTR_SLUFS]           = lsp_max(m->vValues[MTR_SLUFS], c_max);

            // Compute Long-term LUFS value
            m->sLLufs.bind(0, a);
            m->sLLufs.bind(1, b);
            m->sLLufs.process(NULL, samples, dspu::bs::DBFS_TO_LUFS_SHIFT_GAIN);
            c_max                           = m->sLLufs.loudness();
            m->vValues[MTR_LLUFS]           = lsp_max(m->vValues[MTR_LLUFS], c_max);

            // Compute Integrated LUFS value
            m->sILufs.bind(0, a);
            m->sILufs.bind(1, b);
            m->sILufs.process(NULL, samples, dspu::bs::DBFS_TO_LUFS_SHIFT_GAIN);
            c_max                           = m->sILufs.loudness();
            m->vValues[MTR_ILUFS]           = lsp_max(m->vValues[MTR_ILUFS], c_max);

            // Mid/Side balance
            dsp::lr_to_ms(tmp_a, tmp_b, a, b, samples);
            m->sMSBalance.process(tmp_a, tmp_a, tmp_b, samples);
            dsp::minmax(tmp_a, samples, &c_min, &c_max);
            c_max                           = lsp_max(c_min, c_max);
            m->vValues[MTR_MSBALANCE]       = lsp_max(m->vValues[MTR_MSBALANCE], c_max);

            // Compute RMS values
            m->sRMSMeter.process(tmp_a, vin, samples);
            c_max                           = dsp::max(tmp_a, samples);
            m->vValues[MTR_RMS]             = lsp_max(m->vValues[MTR_RMS], c_max);

            // Compute true peak values
            m->sTPMeter[0].process(tmp_a, a, samples);
            m->sTPMeter[1].process(tmp_b, b, samples);
            dsp::pamax3(tmp_a, tmp_a, tmp_b, samples);
            m->sTPPeak.process(tmp_a, samples);
            m->vValues[MTR_TRUE_PEAK]       = m->sTPPeak.value();
        }

        void stereo_scissors::process(size_t samples)
        {
            bind_buffers();
            reset_meters();

            // Perform main processing
            float *ins[2], *outs[2], *cvt[2];
            for (size_t offset=0; offset<samples;)
            {
                const size_t to_do  = lsp_min(samples - offset, BUFFER_SIZE);

                ins[0]              = vChannels[0].vIn;
                ins[1]              = vChannels[1].vIn;
                outs[0]             = vChannels[0].vData;
                outs[1]             = vChannels[1].vData;
                cvt[0]              = vChannels[0].vConvert;
                cvt[1]              = vChannels[1].vConvert;

                // Apply input setup
                if (apply_input(cvt, ins, to_do))
                {
                    ins[0]              = cvt[0];
                    ins[1]              = cvt[1];
                }
                else
                {
                    cvt[0]              = ins[0];
                    cvt[1]              = ins[1];
                }

                // Perform input metering
                {
                    const float in_left     = dsp::abs_max(ins[0], to_do);
                    const float in_right    = dsp::abs_max(ins[1], to_do);
                    vChannels[0].fLevelIn   = lsp_max(vChannels[0].fLevelIn, in_left);
                    vChannels[1].fLevelIn   = lsp_max(vChannels[1].fLevelIn, in_right);

                    process_meters(&vMeters[MTRP_IN], ins[0], ins[1], to_do);
                }

                // Apply pre-clipping
                if (process_clipper(&sInClip, ins, outs, offset, samples, to_do))
                {
                    ins[0]              = outs[0];
                    ins[1]              = outs[1];
                }

                // Process stage 1
                process_stage(&sLRProc, ins, outs, offset, samples, to_do);

                // Perform in-place left-right -> mid-side transform
                dsp::lr_to_ms(
                    outs[0], outs[1],
                    outs[0], outs[1],
                    to_do);

                // Process stage 2, result should be stored in another temporary buffer
                ins[0]              = outs[0];
                ins[1]              = outs[1];
                process_stage(&sMSProc, ins, outs, offset, samples, to_do);

                // Perform in-place reverse mid-side -> left-right transform
                dsp::ms_to_lr(
                    outs[0], outs[1],
                    outs[0], outs[1],
                    to_do);

                // Apply in-place post-clipping
                process_clipper(&sOutClip, outs, outs, offset, samples, to_do);

                // Apply goniometer and output meters for pre-metering
                if (nMetering == METERING_PRE)
                {
                    process_goniometer(cvt, outs, to_do);

                    const float out_left    = dsp::abs_max(outs[0], to_do);
                    const float out_right   = dsp::abs_max(outs[1], to_do);
                    vChannels[0].fLevelOut  = lsp_max(vChannels[0].fLevelOut, out_left);
                    vChannels[1].fLevelOut  = lsp_max(vChannels[1].fLevelOut, out_right);
                    process_meters(&vMeters[MTRP_OUT], outs[0], outs[1], to_do);
                }

                // Apply monitoring setup, in-place
                apply_monitoring(outs, to_do);

                // Apply goniometer and output meters for post-metering
                if (nMetering == METERING_POST)
                {
                    process_goniometer(cvt, outs, to_do);

                    const float out_left    = dsp::abs_max(outs[0], to_do);
                    const float out_right   = dsp::abs_max(outs[1], to_do);
                    vChannels[0].fLevelOut  = lsp_max(vChannels[0].fLevelOut, out_left);
                    vChannels[1].fLevelOut  = lsp_max(vChannels[1].fLevelOut, out_right);

                    process_meters(&vMeters[MTRP_OUT], outs[0], outs[1], to_do);
                }

                // Apply bypasses
                for (size_t i=0; i<2; ++i)
                {
                    channel_t * const c     = &vChannels[i];
                    c->sBypass.process(c->vOut, c->vIn, outs[i], to_do);
                }

                // Advance pointers and offsets
                advance_buffers(to_do);
                offset             += to_do;
            }

            // Commit new state of stereo processors
            sLRProc.sOld            = sLRProc.sNew;
            sMSProc.sOld            = sMSProc.sNew;
            sInClip.fPreGainOld     = sInClip.fPreGainNew;
            sInClip.fPostGainOld    = sInClip.fPostGainNew;
            sOutClip.fPreGainOld    = sOutClip.fPreGainNew;
            sOutClip.fPostGainOld   = sOutClip.fPostGainNew;

            // Output meters and graphs
            output_meters();
        }

        void stereo_scissors::dump(dspu::IStateDumper *v) const
        {
            plug::Module::dump(v);

            // It is very useful to dump plugin state for debug purposes
            v->begin_array("vChannels", vChannels, 2);
            for (size_t i=0; i<2; ++i)
            {
                const channel_t * const c   = &vChannels[i];

                v->begin_object(c, sizeof(channel_t));
                {
                    v->write_object("sBypass", &c->sBypass);

                    v->write("pIn", c->pIn);
                    v->write("pOut", c->pOut);
                }
                v->end_object();
            }
            v->end_array();

            v->writev("vBuffer", vBuffer, 2);
            v->writev("vRamp", vRamp, 2);

            v->write("pBypass", pBypass);

            v->write("pData", pData);
        }

    } /* namespace plugins */
} /* namespace lsp */


