// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_task_diagnostics.h"
#include "game/debug_log.h"
#include <array>
#include <cstdio>
namespace GameExtensions::AIField::Diagnostics {
namespace {
struct RecordView {
    uint64_t sequence,task;
    int frame,house,unit,source,target,stage,reason;
};
std::array<RecordView,192> ring{};
std::array<uint64_t,32> ended{};
uint64_t next=1,dropped=0,reportedDropped=0;
unsigned head=0,size=0,stages=0,terminals=0;
int budgetFrame=-1,flushFrame=-1,summaryFrame=-1;
bool system=false,garrison=false;
}
void Clear() {
    head=size=stages=terminals=0;next=1;dropped=reportedDropped=0;ended={};
    budgetFrame=flushFrame=summaryFrame=-1;system=garrison=false;
}
void Configure(bool all,bool reservations) {Clear();system=all;garrison=reservations;}
void Record(const FootClass* unit,int stage,int reason,int target,uint64_t task) noexcept {
    const bool reservation=unit && unit->AIJob.kind==2;
    if (!system && !(garrison && reservation)) return;
    if (budgetFrame!=Frame) {budgetFrame=Frame;stages=terminals=0;}
    const bool terminal=stage==3 || stage==11;
    if (terminal) {
        const unsigned bucket=unsigned(reason)<ended.size() ? unsigned(reason):unsigned(ended.size()-1);
        if (ended[bucket]!=UINT64_MAX) ++ended[bucket];
    }
    auto& used=terminal ? terminals:stages;
    if (used>=(terminal ? 128u:256u)) {++dropped;return;}
    ++used;
    // Diagnostic retention is bounded and never owns a live reference.
    // Overflow keeps the newest observation and counts the discarded one.
    if (size==ring.size()) {head=(head+1)%ring.size();--size;++dropped;}
    auto& r=ring[(head+size++)%ring.size()];
    r={next++,task ? task:unit ? unit->AIJob.id:0,Frame,
        unit && unit->House ? unit->House->Fetch_ID():-1,unit ? unit->Fetch_ID():-1,
        unit ? unit->AIJob.kind:0,target,stage,reason};
}
void Flush() {
    if ((!system && !garrison) || flushFrame==Frame) return;
    flushFrame=Frame;
    for (unsigned n=0;n<2 && size;++n) {
        const auto r=ring[head];head=(head+1)%ring.size();--size;
        YR::DebugLog::Write("[AI.Task] seq=%llu frame=%d house=%d unit=%d source=%d task=%llu target=%d stage=%d reason=%d",
            static_cast<unsigned long long>(r.sequence),r.frame,r.house,r.unit,r.source,
            static_cast<unsigned long long>(r.task),r.target,r.stage,r.reason);
    }
    if (summaryFrame>=0 && Frame>=summaryFrame && Frame-summaryFrame<900) return;
    summaryFrame=Frame;
    char detail[1024]{};size_t used=0;
    // Fixed reason counters only; no collection of game objects is walked.
    for (unsigned i=0;i<ended.size();++i) if (ended[i]) {
        const int written=std::snprintf(detail+used,sizeof(detail)-used," %u:%llu",i,
            static_cast<unsigned long long>(ended[i]));
        if (written<0 || size_t(written)>=sizeof(detail)-used) break;
        used+=size_t(written);
    }
    YR::DebugLog::Write("[AI.Task.Summary] frame=%d queued=%u dropped=%llu new-dropped=%llu ends=%s",Frame,size,
        static_cast<unsigned long long>(dropped),static_cast<unsigned long long>(dropped-reportedDropped),detail);
    reportedDropped=dropped;
}
}
