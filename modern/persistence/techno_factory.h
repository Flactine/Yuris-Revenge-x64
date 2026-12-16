// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <unknwn.h>
#include "classfactory.h"

class BuildingClass;
class UnitClass;
class InfantryClass;
class AircraftClass;
class HouseClass;
class FactoryClass;

// The stock OLE factory calls the gameplay constructor, then IPersistStream::Load.
// Declare these specializations wherever the concrete types are visible so that
// both the engine and standalone OLE clients use the same construction path.
template<> HRESULT STDMETHODCALLTYPE TClassFactory<BuildingClass>::CreateInstance(IUnknown *, REFIID, void **);
template<> HRESULT STDMETHODCALLTYPE TClassFactory<UnitClass>::CreateInstance(IUnknown *, REFIID, void **);
template<> HRESULT STDMETHODCALLTYPE TClassFactory<InfantryClass>::CreateInstance(IUnknown *, REFIID, void **);
template<> HRESULT STDMETHODCALLTYPE TClassFactory<AircraftClass>::CreateInstance(IUnknown *, REFIID, void **);
template<> HRESULT STDMETHODCALLTYPE TClassFactory<HouseClass>::CreateInstance(IUnknown *, REFIID, void **);
template<> HRESULT STDMETHODCALLTYPE TClassFactory<FactoryClass>::CreateInstance(IUnknown *, REFIID, void **);

namespace NativeSave {
// Limited to the allocation itself, never to an entire scenario or simulation tick.
inline thread_local bool constructingTechno = false;
}
