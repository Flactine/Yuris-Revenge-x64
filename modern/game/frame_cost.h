// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once

namespace FrameCost {
enum Stage {
    Work, Render, Logic, Shroud, Teams, Lighting, Objects, Houses,
    FrameSpan, Input, Sync, Pan, Background, Sidebar, Foreground, Overlay, Blit,
    Buildings, DrawObjects, Effects, DrawUnits, DrawAnims, DrawParticles,
    DrawBuildings, DrawOther, ReplaySelected, ReplayPublished, ReplayFlush,
    Submit, Present, CpuVoxel, CpuRle, Tiles, DrawShroud, ReplayDependencies, ReplayPaint,
    LogicTriggers, LogicEnvironment, LogicResources, LogicEffects, LogicMap, LogicFactories, SceneRaster,
    WorkThreadCpu, InputMap, InputKeys, InputFog, InputHud,
    Playback, LayerSort, AutoSave, AfterLogic, MapScroll, PlanningMessages, QueueAI, PlanningCleanup, ExecuteList, ExecuteEvent, Callback,
    AudioUpdate, AudioEvents, SoundService, SpeakAI, ThemeAI, MouseService,
    AiUnits, AiInfantry, AiAircraft, AiBuildings, AiAnims, AiBullets, AiParticles, AiOther,
    FxSpotlight, FxLaser, FxBolt, FxTrail, FxBeam,
    TileBase, TileFog, TileOverlay, TileTerrain, TileShadow, ReplaySelect,
    BlitSetup, BlitCopy, BlitFallback, BlitPublish, PublishPlanes, PublishCommands, InputControls, InputScreenAI,
    AudioSort, AudioService, AudioCleanup, AudioStart, AudioSamples, SpotlightReplay, AnimReplay,
    AudioChannelPrepare, AudioCacheMiss, OverlayResource, OverlayOther, OverlayShadow, OverlayReplay, GpuScene,
    CommandBins, SplitBins, PathSearch, ThreatScan, UnitBase, UnitTechno, UnitMission, UnitMove, UnitFire,
    CellWalk, ApproachTarget, MouseWait, TraceCapture, TracePublish,
    HudInterval, PresentInterval, CaptureClose, RasterPrepare, RasterProjection, RasterPlanes, RasterUpload, RasterDispatch,
    SaveCapture, SavePolicy, SaveObjects, SaveCheckpoint,
    EffectDisks, EffectSpotlights, EffectLasers, EffectNuke, EffectDominator, EffectChrono, EffectStorm,
    EffectRadiation, TintSources, TintTiles, TintSchemes, TintHash, TintCells, TerrainCompact,
    BuildingReplay, OtherReplay, RasterShroud, RasterUploadCommands, RasterUploadRows,
    RasterUploadArt, RasterUploadBins, FacadeBake, ShadowProject, FacadeWarm, ShadowWarm,
    PresentProbe, PresentRetry, PresentOverlap, ShadowBatch, Count
};
enum Metric {
    DirtyRects, DirtyCells, FullRedraws, UnitDraws, AnimDraws, ParticleDraws, BuildingDraws,
    OtherDraws, VoxelQueued, SceneCommands, TerrainCpu, SelectedReplays, PublishedReplays,
    FlushReplays, SidebarReplays, ReplayCommands, Presents, CpuVoxels, RleFallbacks, QueuedCommands,
    ClientLaunch, GameSpeed, ProcessCpus, DDrawLoaded, WarpPresents,
    CpuTimeValid, EventsExecuted, PeakEventType, PeakEventUs, AiCalls, PeakAiRtti, PeakAiUs, ShadowCulls,
    TerrainBudgetDrops, TerrainReused, VisibleComparedPixels, VisibleFallbacks, PeakAiAnimIndexPlusOne,
    SpotlightQueued, SpotlightFallback, PeakDrawAnimIndexPlusOne, PeakDrawAnimUs, AudioEventCount,
    AudioHits, AudioMisses, AudioEvictions, AudioFailures, PeakSampleIdPlusOne, PeakSampleUs,
    AudioChannels, AudioPreemptions, AudioRejected, OverlayResources, OverlayOthers, OverlayShadows, RedrawReasons,
    BinBatches, BinCommands, BinIndices, SplitBatches, SplitCommands, SplitIndices, BinFailures,
    PathCalls, PathFailures, PathRetries, PathNodes, HierNodes, PeakPathUs,
    ThreatCalls, ThreatCells, ThreatCandidates, PeakThreatUs, PeakUnitTypePlusOne, PeakUnitMissionPlusOne,
    WalkCalls, WalkFailures, PeakWalkUs, ApproachCalls, ApproachTargetChecks, ApproachDestChecks,
    ApproachTargetRepeats, ApproachDestRepeats, ApproachWalkMismatches, ApproachWalkUntracked,
    WorkThreadKCycles, CycleTimeValid, MouseTimeouts,
    BorrowBusy, BorrowRecovered, BorrowTimeout, PrimaryBusy, SourceFailed, DrawSkipped, ShakeFrames,
    TerrainPressure, TerrainCompactions, TerrainCommands, TerrainGrowth, TerrainRows, TerrainWords,
    TerrainTables, TerrainLookups, TerrainReclaimedRows, TerrainReclaimedWords,
    PeakOtherRtti, PeakOtherUs, IndexedDepthQueued, RasterRowBytes,
    ForegroundBypassed, ShroudChecks, ShroudCulls, GroundViewRebuilds, GroundViewSkipped,
    BinLayoutHits, BinUploadBytesSaved, PresentDeferred, PresentFallback,
    ShadowJobs, ShadowWorkers, ShadowReady, ShadowLate, MetricCount
};
constexpr unsigned SlowUs = 20000;
enum RedrawReason : unsigned { Requested = 1, LargePan = 2, LostTerrain = 4, PreviousPan = 8, CopyFailed = 16 };
struct Distribution {
    // 0.1 ms buckets through 100 ms. Keep the true maximum even for overflow.
    unsigned bins[1001]{};
    unsigned samples{};
    unsigned worst{};
    unsigned long long total{};

    void Record(unsigned us) {
        ++bins[us >= 100000 ? 1000 : us / 100];
        ++samples;
        if (us > worst) worst = us;
        total += us;
    }
    unsigned Percentile(unsigned percent) const {
        auto rank = (static_cast<unsigned long long>(samples) * percent + 99) / 100;
        for (unsigned i = 0; i < 1001; ++i) {
            if (bins[i] >= rank) return i * 100;
            rank -= bins[i];
        }
        return 0;
    }
};
constexpr unsigned Group(unsigned frame) {
    return frame % 120 == 0 ? 2 : frame % 8 == 0 ? 1 : 0;
}

// Paint callbacks on other threads must never write into the game loop's sample.
inline thread_local bool active = false;
// Diagnostics reuse the CPU timers without starting a CSV capture, GPU
// queries, object-name lookups or a second pass over the scene.
namespace Local {
inline thread_local unsigned level{};
// Sum of exclusive durations already charged on this thread. A nested
// scope's entire duration is accounted for exactly once when it returns.
inline thread_local long long accounted{};
inline long long Charge(long long elapsed,long long before) {
    const auto child = accounted-before;
    const auto own = elapsed > child && child >= 0 ? elapsed-child : 0;
    accounted += own;
    return own;
}
struct AudioSnapshot {
    int setting{}, track{}, volume{}, gain[6]{-1,-1,-1,-1,-1,-1};
    unsigned available{};
    bool operator==(const AudioSnapshot&) const = default;
};
inline thread_local bool audioDue{};
void Audio(const AudioSnapshot& sample);
inline thread_local bool sampleDraw{};
void Drawing(bool active);
struct DrawWindow {
    bool enabled=sampleDraw;
    DrawWindow() { if (enabled) Drawing(true); }
    ~DrawWindow() { if (enabled && sampleDraw) Drawing(false); }
};
inline bool Wants(Stage stage) {
    if (!level) return false;
    switch (stage) {
    case Sidebar: case InputHud: case Overlay: case AfterLogic: case LogicFactories:
    case AudioUpdate: case AudioEvents: case SoundService: case SpeakAI: case ThemeAI:
        return true;
    case AiUnits: case AiInfantry: case AiAircraft: case AiBuildings: case AiAnims:
    case AiBullets: case AiParticles: case Houses: case Background: case Foreground:
    case DrawParticles: case Logic: case Render: case Tiles: case DrawShroud: case Buildings:
    case TileBase: case TileFog: case TileOverlay: case TileTerrain: case TileShadow:
        return level >= 2;
    case DrawObjects: case DrawAnims: case DrawUnits: case DrawBuildings: case DrawOther:
    case FxSpotlight: case FxLaser: case FxBolt: case FxTrail: case FxBeam: case CpuVoxel:
        return level >= 3;
    default: return false;
    }
}
}
inline thread_local unsigned metrics[MetricCount]{};
inline void Add(Metric metric, unsigned n = 1) {
    if (active) metrics[metric] += n;
}
using AnimLookup = const char* (*)(unsigned index);
void Begin(unsigned frame, AnimLookup lookup = nullptr);
// Attribute nested CPU replays without a new clock query or a second draw walk.
inline thread_local Stage replayParent = Count;
struct ReplayScope {
    Stage previous;
    explicit ReplayScope(Stage parent) : previous(replayParent) { replayParent = parent; }
    ~ReplayScope() { replayParent = previous; }
};
struct SceneSample { unsigned batch, frame, slot; };
SceneSample CaptureScene();
void RecordScene(SceneSample sample, unsigned us);
void RecordAudioMiss(int id, long long start);
void RecordHud(long long intervalUs);
// A refused probe costs CPU time but does not advance the display clock.
enum class PresentCall { Sync, Probe, Busy, Unsupported, Retry };
long long RecordPresent(PresentCall call, long long start, bool accepted, bool warp, long long queuedAt = 0);
void EndWork();
void Finish();
void Flush();
long long Now();
long long Record(Stage stage, long long start, long long before=Local::accounted);
// Snapshot the ID before dispatch. AI and event handlers may remove their own object.
struct UnitSnapshot {
    unsigned typePlusOne{}, missionPlusOne{};
};
void RecordCall(Stage stage, unsigned kind, long long start, unsigned animIndexPlusOne = 0, UnitSnapshot unit = {}, long long before=Local::accounted);
void RecordSearch(Stage stage, long long start);
struct SearchTimer {
    Stage stage;
    long long start;
    explicit SearchTimer(Stage s) : stage(s), start(active ? Now() : 0) {}
    ~SearchTimer() { if (start) RecordSearch(stage, start); }
};
inline void Binned(bool split, unsigned commands, unsigned indices) {
    if (!active) return;
    ++metrics[split ? SplitBatches : BinBatches];
    metrics[split ? SplitCommands : BinCommands] += commands;
    metrics[split ? SplitIndices : BinIndices] += indices;
}
struct CallTimer {
    Stage stage;
    unsigned kind;
    long long start;
    unsigned animIndexPlusOne;
    UnitSnapshot unit;
    CallTimer(Stage s, unsigned id, unsigned anim = 0) : stage(s), kind(id), start(active || Local::Wants(s) ? Now() : 0), animIndexPlusOne(anim) {}
    long long before=start ? Local::accounted : 0;
    ~CallTimer() { if (start) RecordCall(stage, kind, start, animIndexPlusOne, unit,before); }
};
struct Timer {
    Stage stage;
    long long start;
    bool enabled;
    long long before=start ? Local::accounted : 0;
    explicit Timer(Stage s, bool on = true) : stage(s), start(on && (active || Local::Wants(s)) ? Now() : 0), enabled(on) {}
    void Next(Stage next) {
        if (start) start = Record(stage, start,before);
        if (!active && Local::level) {
            if (!enabled || !Local::Wants(next)) start = 0;
            else if (!start) start = Now();
        }
        if (start) before=Local::accounted;
        stage = next;
    }
    void Stop() {
        if (start) {
            Record(stage, start,before);
            start = 0;
        }
    }
    ~Timer() { Stop(); }
};
}
