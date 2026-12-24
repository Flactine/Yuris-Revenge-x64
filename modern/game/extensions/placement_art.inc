// SPDX-License-Identifier: GPL-3.0-or-later
// The host caches the selected drawing plans until the rules epoch ends.
const PlacementArt* PreviewArt(const BuildingTypeClass* t) {
    if (!t || !session.placeGrid.preview || !Active()) return nullptr;
    const auto it=session.previews.find(t);
    const auto& art=it==session.previews.end() ? session.preview : it->second;
    return art.preview ? &art : nullptr;
}
const PlacementGrid* GridStyle() {
    const auto& grid=session.placeGrid;
    return (grid.fill || grid.expand || grid.corners || grid.alpha || grid.preview) && Active() ? &grid : nullptr;
}
