#pragma once

namespace YR::ProductionAnimation {
// Only resolve a local image for games without network or replay peers.
// Get_Image_Data also handles DemandLoad and the secondary theater name.
template<class Type>
bool RoofAvailable(const Type* type, bool local)
{
    return type && (!local || type->Get_Image_Data() != nullptr);
}
}
