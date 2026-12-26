// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "abstract.h"
#include "stage.h"
#include "vector.h"
#include "techno.h"

template<class T> class DynamicVectorClass;
class TechnoTypeClass;
class TechnoClass;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace YR::Common::Production::Engine { struct Orders; }
namespace GameExtensions::LineJob { struct Job; }
namespace GameExtensions::Core { struct Job; }
#endif

class FactoryClass : public AbstractClass
{
		friend class HouseClass;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        friend struct YR::Common::Production::Engine::Orders;
        friend struct GameExtensions::LineJob::Job;
        friend struct GameExtensions::Core::Job;
        void Advance_Production(TechnoClass* producer);
        bool Cancel_Current(int &refund, bool consume = false);
#endif

		typedef AbstractClass BASECLASS;

	public:
		YR_COLLECT_LINKS;
		friend void Recalc_House_Factories(HouseClass *house);

	public:
		FactoryClass(void);
		FactoryClass(NoInitClass const & x) : BASECLASS(x), Production(x) {};
		~FactoryClass(void);

		virtual HRESULT STDMETHODCALLTYPE GetClassID(CLSID * retval) override;
		virtual HRESULT STDMETHODCALLTYPE Load(IStream * stream) override;
		virtual HRESULT STDMETHODCALLTYPE Save(IStream * stream, BOOL cleardirty) override;

		virtual void Detach(AbstractClass const * target, bool all = true) override;

		virtual RTTIType Fetch_RTTI(void) const override { return(RTTI_FACTORY); };
		virtual int Fetch_Object_Size(void) const override { return(sizeof(*this)); };
		virtual void Compute_CRC(CRCEngine &) const override;

		bool Abandon(void);
		bool Completed(void);
		bool Has_Changed(void);
		bool Has_Completed(void);
		bool Is_On_Hold(void) const;
		bool Is_Building(void) const {return(Production.Fetch_Rate() != 0 && !IsSuspended);};
		bool Is_Suspended(void) const {return(Object != NULL && IsSuspended);}
		bool Set(TechnoTypeClass const & object, HouseClass & house, bool resume);
		bool Set(int const & type, HouseClass & house);
		bool Start(bool onhold);
		bool Suspend(bool onhold=true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool Redeem_Production(TechnoClass* producer = nullptr);
		int PendingCount() const { return QueuedObjects.Count(); }
		const TechnoTypeClass* PendingAt(int i) const
		{
			return unsigned(i) < unsigned(QueuedObjects.Count()) ? QueuedObjects[i] : nullptr;
		}
		int Outstanding() const { return Balance; }
		// A building-local order is independent of the house sidebar queue.
		void Set_Local_Power(bool online)
		{
			if (!Object || Is_Finished()) return;
			if (!online) Suspend(false);
			else if (IsSuspended && !IsOnHold) Start(false);
		}
#endif
		int Completion(void);
		TechnoClass * Get_Object(void) const;
		int Get_Special_Item(void) const;
		void AI(void);
		void Set(TechnoClass & object);
		HouseClass * Get_House(void) {return(House);};
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Native yard orders never probe aircraft pads. Keep this order's
		// mode in the saved probe slot (-1 idle, >=0 pad retry frame).
		static constexpr int AI_SITE_PROBE = -2;
		bool Is_AI_Site() const { return !LineInterval && LineProbe==AI_SITE_PROBE; }
		void Bind_AI_Site() { LineProbe=AI_SITE_PROBE; }
		// Nonzero only for a standalone DLL order. Preserved by NoInit.
		unsigned long long ModuleProvider;
        unsigned long long AITaskID;int AITaskStarted;
#endif
		char const * Name(void) {return("Factory");}

		int Build_Rate(void) const;

		void Resume_Queue(void);
		bool Remove_From_Queue(const TechnoTypeClass *type);
		int Total(const TechnoTypeClass *type);
		bool Is_Queued(const TechnoTypeClass *type);

		bool Has_Production_Target(void) const
		{
			if (Object != NULL) return(true);
			if (QueuedObjects.Count() > 0) return(true);
			return(false);
		}

		bool Is_Currently_Producing(const TechnoTypeClass * type) const
		{
			if (Object == NULL) return(false);
			if (Object->TClass == NULL) return(true);
			if (Object->TClass == type) return(true);
			return(false);
		}

		enum StepCountEnum {
			STEP_COUNT=54
		};
	protected:

		bool Is_Finished(void)
		{
			if (Object && Production.Fetch_Stage() == STEP_COUNT) {
				return(true);
			}
			if (SpecialItem != SUPER_NONE && Production.Fetch_Stage() == STEP_COUNT) {
				return(true);
			}
			return(false);
		}

		int Cost_Per_Tick(void);

	private:

		StageClass Production;

		DynamicVectorClass<const TechnoTypeClass *> QueuedObjects;

		YR_OBJECT_LINK(TechnoClass, Object);

		bool OnHold;

		bool IsDifferent;

		int Balance;
		int OriginalBalance;

		int SpecialItem;

		HouseClass  * House;

		bool IsSuspended;

		bool IsOnHold;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A nonzero interval makes the producer the sole clock owner.
		// No member initializers: NoInit must preserve the saved clock.
		int LineInterval, LineElapsed, LineFrame, LineProbe;
		// The facility that owns the progress bar, never the borrowed exit.
		// Preserve its stable ID through detached delivery and deployment.
		int CoreProducerID;
		// Placement-first core orders keep their target separate from the clock.
		int CorePlacement, CoreTarget; // 0 normal, 1 awaiting target, 2 target accepted
#endif
};

void Recalc_House_Factories(HouseClass *house);
