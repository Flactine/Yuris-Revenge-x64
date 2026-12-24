// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions::Placing. The cursor is local. Only an
// accepted order retains a validated form index in the save image.
static int dragging=-1;
static Cell anchor;
static unsigned initial{}, direction{};
unsigned CursorDirection() { return direction; }
void ResetDrag(bool accepted)
{
    dragging=-1;
    if (accepted) direction=initial;
}
unsigned Facing(Cell from,Cell to,unsigned fallback)
{
    if (from==to || to==CELL_NONE) return fallback&31;
    const DirType dir=TVelocity2D<int>(int(to.X)-from.X,int(to.Y)-from.Y).Get_Yaw();
    return unsigned(dir.As_Dir32())&31;
}
static BuildingClass* Pending()
{
    if (!Map.PendingObjectPtr || Map.PendingObjectPtr->RTTI!=RTTI_BUILDING || !PlayerPtr || Session.Play) return nullptr;
    auto* job=static_cast<BuildingClass*>(Map.PendingObjectPtr);
    return job->House==PlayerPtr && job->IsInLimbo && RuleViews::HasForms(job->Class) ? job : nullptr;
}
void Press(const Cell& at)
{
    auto* job=Pending();
    if (!job || !Map.In_Radar(at)) return;
    anchor=at;
    dragging=job->Fetch_ID();
}
BuildingTypeClass* SelectAt(BuildingTypeClass& main,Cell center)
{
    if (!RuleViews::HasForms(&main) || !Map.In_Radar(center) || !Map.Is_Valid(center)) return &main;
    auto* chosen=RuleViews::Form(&main,Map[center].Land_Type()==LAND_WATER,direction);
    return chosen ? chosen : &main;
}
Cell Cursor(const Cell& input)
{
    auto* job=Pending();
    if (!job) { dragging=-1; return input; }
    if (dragging!=job->Fetch_ID()) dragging=-1;
    const Cell center=dragging>=0 ? anchor : input;
    if (dragging>=0) direction=Facing(center,input,direction);
    auto* selected=SelectAt(*job->Class,center);
    if (Map.PendingObject!=selected) {
        Map.PendingObject=selected;
        Map.Set_Cursor_Shape(selected->Occupy_List(true));
        Map.Flag_To_Redraw();
    }
    return center;
}
bool CheckRange(HouseClass& h,BuildingTypeClass& main,Cell center)
{
    if (!RuleViews::HasForms(&main)) return true;
    auto* land=RuleViews::Form(&main,false,direction);
    auto* water=RuleViews::Form(&main,true,direction);
    auto test=[&](BuildingTypeClass* t) {
        if (!t) return true;
        const Cell pos=center-Cell((t->Width()-1)/2,(t->Height(false)-1)/2);
        return Map.In_Radar(pos) && Map.Passes_Proximity_Check(t,HousesType(h.HeapID),t->Occupy_List(true),pos);
    };
    if (land!=water && !B2::Choose(YR_B2_FORM_RANGE,h.HeapID,main.HeapID,center.X,center.Y,1))
        return Map.In_Radar(center) && Map.Is_Valid(center) && test(SelectAt(main,center));
    return test(land) && (land==water || test(water));
}
BuildingTypeClass* Selected(const BuildingClass& job)
{
    const int id=job.PlacementForm;
    if (unsigned(id)>=unsigned(BuildingTypes.Count())) return job.Class;
    auto* form=BuildingTypes[id];
    return form && RuleViews::AcceptForm(job.Class,form) ? form : job.Class;
}
bool Prepare(BuildingClass& job,BuildingTypeClass* form)
{
    if (!job.IsInLimbo || !job.Class || !form) return false;
    if (form==job.Class) { job.PlacementForm=-1; return true; }
    if (!RuleViews::AcceptForm(job.Class,form) || !job.House ||
        BuildLimits::Blocked(*job.House,*form,false)) return false;
    job.PlacementForm=form->HeapID;
    return true;
}
void Discard(TechnoClass* object)
{
    if (!object) return;
    ++ScenarioInit;
    YR::Common::Engine::AbandonScope abandoned(object);
    delete object;
    --ScenarioInit;
}
