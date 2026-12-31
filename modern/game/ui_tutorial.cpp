// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui_tutorial_runtime.h"

namespace YR::Tutorial {
namespace {
std::wstring label(View text,const wchar_t* fallback) {
    return text.empty()?std::wstring(fallback):Wide(text);
}
std::wstring body(View text) {
    auto result=Wide(text);
    for(size_t i=0;(i=result.find(L"\\n",i))!=std::wstring::npos;++i)result.replace(i,2,L"\n");
    return result;
}
}

void Guide::hide() {
    // Suppress the matching up even if a resize/modal change hid the card.
    bool held=Input::takes(input.captured);
    input={};
    if(held)input.captured=Press::Panel;
    published=false;
    owner=top=nullptr;
}
void Guide::set(int index) {
    hide();
    state.reset(index);
    page=0;
    lastStep=-1;
    origin=nullptr;
    observed={};
    if(index>=0) {
        observed.wanted=&cfg.steps[index].target;
        if(Wants(Kind::Widget))observed.label=Wide(observed.wanted->key);
    }
}
void Guide::advance() {
    set(size_t(state.index+1)<cfg.steps.size()?state.index+1:-1);
}
void Guide::configure(Config value) {
    stop();
    cfg=std::move(value);
    automatic=cfg.enabled&&cfg.autoStart&&!cfg.steps.empty();
}
void Guide::stop() noexcept {
    automatic=wasLoading=keyHeld=inBattle=false;
    input={};set(-1);
}
bool Guide::eligible(const Scene& scene,const Target& target) const {
    if(scene.loading||target.kind==Kind::Loading)return scene.loading&&target.kind==Kind::Loading;
    if(target.kind==Kind::Dialog)return scene.dialog&&(!target.id||scene.dialogId==target.id);
    return !target.battle()||(scene.battle&&!scene.dialog);
}
Caption Guide::caption(const Step& s,bool missing) const {
    const bool last=size_t(state.index+1)==cfg.steps.size();
    Caption c;
    c.speaker=label(cfg.speaker,L"操作教学")+L"    "+std::to_wstring(state.index+1)+L" / "+std::to_wstring(cfg.steps.size());
    c.title=Wide(s.title);
    c.body=missing?(s.hint.empty()?label(cfg.missing,L"目标暂不可用。请先打开对应界面，或跳过这一步。"):body(s.hint)):body(s.text);
    if(missing)c.action=label(cfg.bypass,L"跳过此步");
    else if(s.advance!=Advance::Next)c.action=label(cfg.waiting,L"等待操作");
    else c.action=last?label(cfg.finish,L"完成"):label(cfg.next,L"下一步");
    c.skip=label(cfg.skip,L"结束教学");
    c.more=label(cfg.more,L"继续阅读");
    return c;
}

Display::BattleHudView Guide::prepare(const Scene& scene) {
    if(!cfg.enabled||!scene.focused||scene.movie||!scene.screen){
        hide();return {};
    }
    if(automatic&&eligible(scene,cfg.steps.front().target)){
        automatic=false;set(0);
    }
    if(state.index<0)return {};
    if(wasLoading&&!scene.loading&&Wants(Kind::Loading)&&state.appeared)advance();
    wasLoading=scene.loading;
    if(scene.battle)inBattle=true;
    if(inBattle&&!scene.battle&&!scene.dialog&&!scene.loading&&observed.wanted&&observed.wanted->battle()){
        set(-1);inBattle=false;
    }
    while(state.index>=0){
        const auto& step=cfg.steps[state.index];
        const auto& t=step.target;
        bool here=eligible(scene,t);
        Control control{};
        if(here){
            if(t.kind==Kind::Dialog)control=Locate(scene.window,scene.dialog,t,scene.popup);
            else if(t.kind==Kind::Screen||t.kind==Kind::Loading)control={scene.screen,0,false,true};
            else if(scene.lookup)control=scene.lookup(t,scene.screen);
        }
        const Box target=control.rect?Clip(Within(control.rect,step.area),scene.screen):Box{};
        const bool available=target && (step.advance==Advance::Next||control.enabled)
            && (step.advance!=Advance::Change||control.sampled);
        if(t.kind==Kind::Dialog&&here&&origin!=scene.dialog){
            origin=scene.dialog;state.hasInitial=false;
        }
        // A selection can collapse a combo's dropdown within the same event.
        // Only a row that has actually been seen in this dialog may advance.
        const bool closedRow=t.row>=0&&!available&&control.sampled&&control.enabled&&state.hasInitial;
        // A previous click may have closed or replaced the dialog. Observe
        // this before the new surface hides the completed step.
        if(!scene.loading&&((step.advance==Advance::Close&&state.appeared&&origin&&!IsWindow(origin))
            ||state.ready(step,available||closedRow,scene.dialog?scene.dialogId:0,scene.repair,scene.sell,control.sampled,control.value))){
            advance();continue;
        }
        if(!here){hide();return {};}
        if(scene.loading&&available)state.appeared=true;
        if(!available&&step.optional){
            // Draw-only anchors need a whole game paint after changing steps.
            if(t.battle()&&!observed.frames){hide();return {};}
            advance();continue;
        }
        if(!available&&t.battle()&&!observed.frames&&t.kind>=Kind::SelectedHealth){
            hide();return {};
        }
        const bool missing=!available;
        const bool entireBattle=t.kind==Kind::Battle&&step.area==Box{0,0,1000,1000};
        const Box ring=target&&target!=scene.screen&&!entireBattle?Highlight(target,scene.screen,step.padding):Box{};
        const bool changed=lastStep!=state.index||lastMissing!=missing||lastScreen!=scene.screen;
        if(changed)page=0;
        if(changed||page!=lastPage||lastRing!=ring){
            const bool manual=missing||step.advance==Advance::Next;
            const bool reused=!changed&&page==lastPage&&image.translate(scene.screen,ring);
            if(!reused&&!image.paint(scene.screen,ring,caption(step,missing),step.shape,manual,page,scene.loading)){
                hide();lastStep=-1;return {};
            }
            page=std::clamp(page,0,image.pages-1);
            lastStep=state.index;lastRing=ring;lastScreen=scene.screen;
            lastMissing=missing;lastPage=page;
        }
        if(changed||owner!=scene.window||top!=scene.dialog)hide();
        input.target=target;input.card=image.card;input.next=image.next;input.skip=image.skip;
        input.clickable=available&&step.advance==Advance::Click;
        owner=scene.window;top=scene.dialog;published=!scene.loading;
        return image.view(scene.screen);
    }
    return {};
}

bool Guide::mouse(const Scene& scene,UINT message,POINT p) {
    const bool down=message==WM_LBUTTONDOWN||message==WM_LBUTTONDBLCLK;
    const bool up=message==WM_LBUTTONUP;
    if(!down&&!up)return false;
    const bool active=published&&state.index>=0&&scene.focused&&!scene.movie&&
        owner==scene.window&&top==scene.dialog&&eligible(scene,*observed.wanted);
    if(down){
        input.captured=active?input.hit(p.x,p.y):Press::None;
        // A double click on Next must not run two lessons or fire a command
        // behind the card. Leave a native double-click on a target untouched.
        if(message==WM_LBUTTONDBLCLK&&Input::takes(input.captured))input.captured=Press::Panel;
        return Input::takes(input.captured);
    }
    const bool swallow=Input::takes(input.captured);
    const auto action=input.release(p.x,p.y);
    if(active){
        if(action==Press::Skip)set(-1);
        if(action==Press::Next){
            if(page+1<image.pages)++page;
            else advance();
        }
        if(action==Press::Target)advance(); // original message still goes to the real target
    }
    return swallow;
}

bool Guide::key(const Scene& scene,UINT message,UINT vk,bool chord,bool repeated) {
    if(!cfg.enabled||cfg.steps.empty()||vk!=shortcut())return false;
    if(message==WM_KEYUP)return std::exchange(keyHeld,false);
    if(message!=WM_KEYDOWN||!scene.focused||scene.movie)return false;
    if(repeated)return keyHeld;
    if(!chord)return false;
    automatic=false;
    inBattle=scene.battle;
    set(state.index<0?0:-1);
    keyHeld=true;
    return true;
}
} // namespace YR::Tutorial
