/*
** actor.h
**
**---------------------------------------------------------------------------
** Copyright 2011 Braden Obrzut
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
**
*/

#ifndef __ACTOR_H__
#define __ACTOR_H__

#include <list>
#include <map>
#include <algorithm>
#include "wl_def.h"
#include "actordef.h"
#include "gamemap.h"
#include "linkedlist.h"
#include "name.h"
#include "dobject.h"
#include "tflags.h"
#include "thinker.h"
#include "actorstore.pb.h"

enum
{
	AMETA_BASE = 0x12000,

	AMETA_Damage,
	AMETA_DropItems,
	AMETA_SecretDeathSound,
	AMETA_GibHealth,
	AMETA_DefaultHealth1,
	AMETA_DefaultHealth2,
	AMETA_DefaultHealth3,
	AMETA_DefaultHealth4,
	AMETA_DefaultHealth5,
	AMETA_DefaultHealth6,
	AMETA_DefaultHealth7,
	AMETA_DefaultHealth8,
	AMETA_DefaultHealth9,
	AMETA_ConversationID,
	AMETA_DamageResistances,
	AMETA_HaloLights,
	AMETA_ZoneLights,
	AMETA_FilterposWraps,
	AMETA_FilterposThrusts,
	AMETA_FilterposWaves,
	AMETA_EnemyFactions,
	AMETA_InterrogateItems,
	AMETA_PickupMessage,
	AMETA_InfoMessage,
	AMETA_Obituary,			// string (player was killed by this actor)
	AMETA_HitObituary,		// string (player was killed by this actor in melee)
};

enum
{
	SPAWN_AllowReplacement = 1,
	SPAWN_Patrol = 2
};

typedef TFlags<ActorFlag> ActorFlags;
DEFINE_TFLAGS_OPERATORS (ActorFlags)

namespace FilterposThrustSource
{
	enum e
	{
		forwardThrust,
		sideThrust,
		rotation,
	};
}

typedef TFlags<ExtraActorFlag> ExtraActorFlags;
DEFINE_TFLAGS_OPERATORS (ExtraActorFlags)

// Used to affect the logic for thing activation through death, USESPECIAL and BUMPSPECIAL
// "thing" refers to what has the flag and the special, "trigger" refers to what used or bumped it
enum EThingSpecialActivationType
{
	THINGSPEC_Default			= 0,		// Normal behavior: a player must be the trigger, and is the activator
	THINGSPEC_ThingActs			= 1,		// The thing itself is the activator of the special
	THINGSPEC_ThingTargets		= 1<<1,		// The thing changes its target to the trigger
	THINGSPEC_TriggerTargets	= 1<<2,		// The trigger changes its target to the thing
	THINGSPEC_MonsterTrigger	= 1<<3,		// The thing can be triggered by a monster
	THINGSPEC_MissileTrigger	= 1<<4,		// The thing can be triggered by a projectile
	THINGSPEC_ClearSpecial		= 1<<5,		// Clears special after successful activation
	THINGSPEC_NoDeathSpecial	= 1<<6,		// Don't activate special on death
	THINGSPEC_TriggerActs		= 1<<7,		// The trigger is the activator of the special
											// (overrides LEVEL_ACTOWNSPECIAL Hexen hack)
	THINGSPEC_Activate			= 1<<8,		// The thing is activated when triggered
	THINGSPEC_Deactivate		= 1<<9,		// The thing is deactivated when triggered
	THINGSPEC_Switch			= 1<<10,	// The thing is alternatively activated and deactivated when triggered
};

template <typename ActorProtoType>
class ActorProtoStore
{
public:
	using Id = size_t;
	using TaggedActorMap = std::map<Id, ActorProtoType>;
	using TaggedActorIterator = typename TaggedActorMap::iterator;

	struct Handle
	{
		Id id = 0;
		TaggedActorIterator iterator = TaggedActorIterator{};
		bool iterator_initialised = false;

		ActorProtoType *operator->()
		{
			if (iterator_initialised)
			{
				return &iterator->second;
			}
			return nullptr;
		}

		ActorProtoType &operator*()
		{
			if (iterator_initialised)
			{
				return iterator->second;
			}
			static ActorProtoType dummy = ActorProtoType{};
			return dummy;
		}
	};

	ActorProtoType &GetActor(Handle &handle)
	{
		if (handle.id != 0)
		{
			if (!handle.iterator_initialised)
			{
				RenewHandle(handle);
			}
		}
		else
		{
			handle = NewActor();
		}
		return *handle;
	}

	ActorProtoType *GetActorKeepNull(Handle &handle)
	{
		if (handle.id != 0)
		{
			if (!handle.iterator_initialised)
			{
				RenewHandle(handle);
			}
			return &(*handle);
		}
		return nullptr;
	}

	void CloneActor(Handle &out_handle, const Handle &handle)
	{
		out_handle = Handle{};
		if (handle.id != 0)
		{
			out_handle = NewActor();

			Handle renewed_handle = handle;
			RenewHandle(renewed_handle);
			*out_handle = *renewed_handle;
		}
	}

	bool RenewHandle(Handle &handle)
	{
		auto it = m_tagged_actors.find(handle.id);
		if (it != std::end(m_tagged_actors))
		{
			handle = Handle{handle.id, it, true};
			return true;
		}
		return false;
	}

	bool EraseActor(Handle &handle)
	{
		if (handle.id == 0 ||
				(!handle.iterator_initialised && !RenewHandle(handle)))
		{
			return false;
		}
		//fprintf(stderr, "removing %d\n", (int)handle.id);
		m_tagged_actors.erase(handle.iterator);
		if (m_tagged_actors.empty())
		{
			m_freed_ids.clear();
		}
		else
		{
			m_freed_ids.push_back(handle.id);
		}
		handle = Handle{};
		return true;
	}

	void Serialize(FArchive &arc);

private:
	Handle NewActor()
	{
		Id id = 0;
		if (!m_freed_ids.empty())
		{
			id = m_freed_ids.front();
			m_freed_ids.pop_front();
		}
		else
		{
			id = m_tagged_actors.size() + 1;
		}
		//fprintf(stderr, "adding %d\n", (int)id);

		auto it = m_tagged_actors.insert(std::begin(m_tagged_actors),
				std::make_pair(id, ActorProtoType{}));
		return Handle{id, it, true};
	}

	TaggedActorMap m_tagged_actors;
	std::list<Id> m_freed_ids;
};

template <typename ActorProtoType>
FArchive &operator<< (FArchive &arc, ActorProtoStore<ActorProtoType> &store)
{
	store.Serialize(arc);
	return arc;
}

template <typename ActorProtoType>
using ActorProtoHandle = typename ActorProtoStore<ActorProtoType>::Handle;

class player_t;
class ClassDef;
class AInventory;
namespace Dialog { struct Page; }
class AActor : public Thinker,
	public EmbeddedList<AActor>::Node
{
	typedef EmbeddedList<AActor>::Node ActorLink;

	DECLARE_CLASS(AActor, Thinker)
	HAS_OBJECT_POINTERS

	public:
		struct DropItem
		{
			public:
				FName			className;
				unsigned int	amount;
				uint8_t			probability;
		};
		typedef LinkedList<DropItem> DropList;

		struct DamageResistance
		{
			public:
				const ClassDef  *damagetype;
				unsigned int	percent;
		};
		typedef LinkedList<DamageResistance> DamageResistanceList;

		struct HaloLight
		{
			public:
				int             id;
				int             light;
				double          radius;
				const ClassDef  *littype;
		};
		typedef LinkedList<HaloLight> HaloLightList;

		struct ZoneLight
		{
			public:
				int             id;
				int             light = 0;
				const ClassDef  *littype = nullptr;
		};
		typedef LinkedList<ZoneLight> ZoneLightList;

		struct FilterposWrap
		{
			public:
				int             id;
				double          x1,x2;
				unsigned int    axis;
		};
		typedef LinkedList<FilterposWrap> FilterposWrapList;

		struct FilterposThrust
		{
			public:
				int             id;
				unsigned int    axis;
				FilterposThrustSource::e src;
		};
		typedef LinkedList<FilterposThrust> FilterposThrustList;

		struct FilterposWave
		{
			public:
				int             id;
				unsigned int    axis;
				double          amplitude;
				double          period;
				int             usesine;
		};
		typedef LinkedList<FilterposWave> FilterposWaveList;

		struct EnemyFaction
		{
			public:
				const ClassDef  *faction;
		};
		typedef LinkedList<EnemyFaction> EnemyFactionList;

		struct InterrogateItem
		{
			public:
				unsigned int    id;
				FString			infoMessage;
				FName           dropItem;
				int             probability;
				int             minAmount;
				int             maxAmount;
		};
		typedef LinkedList<InterrogateItem> InterrogateItemList;

		void			AddInventory(AInventory *item);
		virtual void	BeginPlay() {}
		void			ClearCounters();
		void			ClearInventory();
		virtual void	Destroy();
		virtual void	ObituaryMessage(AActor *attacker) {}
		virtual void	Die();
		void			EnterZone(const MapZone *zone);
		AInventory		*FindInventory(const ClassDef *cls);
		template<class T> T *FindInventory ()
		{
			return static_cast<T *> (FindInventory (RUNTIME_CLASS(T)));
		}
		const Frame		*FindState(const FName &name) const;
		static void		FinishSpawningActors();
		int				GetDamage();
		const AActor	*GetDefault() const;
		DropList		*GetDropList() const;
		HaloLightList		*GetHaloLightList() const;
		ZoneLightList		*GetZoneLightList() const;
		FilterposWrapList		*GetFilterposWrapList() const;
		FilterposThrustList		*GetFilterposThrustList() const;
		FilterposWaveList		*GetFilterposWaveList() const;
		EnemyFactionList		*GetEnemyFactionList() const;
		InterrogateItemList		*GetInterrogateItemList() const;
		const MapZone	*GetZone() const { return soundZone; }
		bool			GiveInventory(const ClassDef *cls, int amount=0, bool allowreplacement=true);
		bool			InStateSequence(const Frame *basestate) const;
		bool			IsFast() const;
		virtual void	PostBeginPlay() {}
		void			RemoveFromWorld();
		virtual void	RemoveInventory(AInventory *item);
		void			Serialize(FArchive &arc);
		void			SetState(const Frame *state, bool norun=false);
		void			SpawnFog();
		static AActor	*Spawn(const ClassDef *type, fixed x, fixed y, fixed z, int flags);
		int32_t			SpawnHealth() const;
		bool			Teleport(fixed x, fixed y, angle_t angle, bool nofog=false);

		virtual void    Activate (AActor *activator);
		virtual void    Deactivate (AActor *activator);

		virtual void	Tick();
		virtual bool	CanTouch() const {return false;}
		virtual void	Touch(AActor *toucher) {}
		virtual const char *InfoMessage ();

		void            ApplyFilterpos (FilterposWrap wrap);
		void            ApplyFilterpos (FilterposThrust thrust);
		void            ApplyFilterpos (FilterposWave wave);

		fixed           &GetCoordRef (unsigned int axis);
		fixed           &GetFilterposWaveOldDelta (int id);

		void PrintInventory();

		static PointerIndexTable<ExpressionNode> damageExpressions;
		static PointerIndexTable<DropList> dropItems;
		static PointerIndexTable<HaloLightList> haloLights;
		static PointerIndexTable<ZoneLightList> zoneLights;
		static PointerIndexTable<FilterposWrapList> filterposWraps;
		static PointerIndexTable<FilterposThrustList> filterposThrusts;
		static PointerIndexTable<FilterposWaveList> filterposWaves;
		static PointerIndexTable<EnemyFactionList> enemyFactions;
		static PointerIndexTable<InterrogateItemList> interrogateItems;

		// Spawned actor ID
		unsigned int spawnid;

		// Basic properties from objtype
		ActorFlags flags;

		// rather than use QWORD we have extra flags
		ExtraActorFlags extraflags;

		int32_t	distance; // if negative, wait for that door to open
		dirtype	dir;
		uint8_t	trydir;

#pragma pack(push, 1)
// MSVC and older versions of GCC don't support constant union parts
// We do this instead of just using a regular word since writing to tilex/y
// indicates an error.
#if !defined(_MSC_VER) && (__GNUC__ > 4 || __GNUC_MINOR__ >= 6)
#define COORD_PART const word
#else
#define COORD_PART word
#endif
		union
		{
			fixed x;
#ifdef __BIG_ENDIAN__
			struct { COORD_PART tilex; COORD_PART fracx; };
#else
			struct { COORD_PART fracx; COORD_PART tilex; };
#endif
		};
		union
		{
			fixed y;
#ifdef __BIG_ENDIAN__
			struct { COORD_PART tiley; COORD_PART fracy; };
#else
			struct { COORD_PART fracy; COORD_PART tiley; };
#endif
		};
#pragma pack(pop)
		fixed z;
		fixed	velx, vely;

		angle_t	angle;
		angle_t pitch;
		int32_t	health;
		int32_t	speed, runspeed;
		int		points;
		fixed	radius;
		fixed	projectilepassheight;
		int     loaded;
		int     zoneindex;
		int     nudgeamount;
		FNameNoInit   reloadammotype;
		FNameNoInit   reloadcliptype;

		const Frame		*state;
		unsigned int	sprite;
		fixed			scaleX, scaleY;
		short			ticcount;

		short       viewx;
		word        viewheight;
		fixed       transx,transy;      // in global coord
		fixed       absx,absy;          // in global coord

		FTextureID	overheadIcon;

		uint16_t	sighttime;
		uint8_t		sightrandom;
		fixed		missilefrequency;
		uint16_t	minmissilechance;
		short		movecount; // Emulation of Doom's movecount
		fixed		meleerange;
		uint16_t	painchance;
		FNameNoInit	activesound, attacksound, deathsound, painsound, seesound;
		FNameNoInit	actionns;

		const Frame *SpawnState, *SeeState, *PathState, *PainState, *MeleeState, *MissileState, *RadiusWakeState;
		short       temp1,hidden;
		fixed		killerx,killery; // For deathcam
		const ClassDef  *killerdamagetype;
		int         picX, picY;
		int         haloLightMask;
		int         zoneLightMask;
		const ClassDef  *litfilter;
		int         singlespawn;
		int         interrogateItemsUsed;
		struct
		{
			uint8_t ammo;
			uint8_t s_tilex;
			uint8_t s_tiley;
		} informant;
		fixed       DamageFactor;

		struct FilterposWaveLastMove
		{
			int id;
			fixed delta;
		};
		TArray<FilterposWaveLastMove> filterposwaveLastMoves;
		const ClassDef  *faction;
		std::pair<bool,unsigned int> spawnThingNum;
		int			activationtype;	// How the thing behaves when activated with USESPECIAL or BUMPSPECIAL

		TObjPtr<AActor> target;
		player_t	*player;	// Only valid with APlayerPawn

		TObjPtr<AActor> missileParent;
		int		PatrolFilterKey;
		bool	PendingPatrolChange;
		angle_t	PendingPatrolAngle;
		dirtype	PendingPatrolDir;

		int		UseTriggerFilterKey;
		bool	FlipSprite;
		std::pair<bool,int>	TwoSidedRotate;

		TObjPtr<AInventory>	inventory;

		const Dialog::Page *conversation;
		const ClassDef  *damagetype;

		ActorProtoHandle<actorstore::Actor> protoHandle;

		static EmbeddedList<AActor>::List actors;
		typedef EmbeddedList<AActor>::Iterator Iterator;
		static Iterator GetIterator() { return Iterator(actors); }

		static ActorProtoStore<actorstore::Actor> actorProtoStore;

		actorstore::Actor &GetProto()
		{
			return actorProtoStore.GetActor(protoHandle);
		}

		bool HasProto()
		{
			if (auto p_proto = actorProtoStore.GetActorKeepNull(protoHandle))
			{
				return true;
			}
			return false;
		}

		void CloneProto(const AActor &actor)
		{
			actorProtoStore.CloneActor(protoHandle, actor.protoHandle);
		}

		template <typename ClassDef>
		auto FindDamageResistanceProto(const ClassDef *damageType)
		{
			auto &actorProto = GetProto();
			auto &dr = *actorProto.mutable_damage_resistance();
			auto it = std::find_if(std::begin(dr), std::end(dr),
				[damageType](auto damageResistance) {
					return damageType != nullptr && damageResistance.damagetype() ==
						static_cast<int32_t>(damageType->ClassIndex);
				});
			if (it != std::end(dr))
			{
				return &(*it);
			}
			return decltype(&(*it)){}; // nullptr
		}

	protected:
		void	Init();

		const MapZone	*soundZone;
};

// This could easily be a bool but then it'd be much harder to find later. ;)
enum replace_t
{
	NO_REPLACE = 0,
	ALLOW_REPLACE = 1
};

template<class T>
inline T *Spawn (fixed x, fixed y, fixed z, replace_t replace)
{
	return static_cast<T *>(AActor::Spawn (RUNTIME_CLASS(T), x, y, z, replace));
}

// Old save compatibility
// FIXME: Remove for 1.4
class AActorProxy : public Thinker
{
	DECLARE_CLASS(AActorProxy, Thinker)

public:
	void Tick() {}

	void Serialize(FArchive &arc);

	TObjPtr<AActor> actualObject;
};

class ALit : public AActor
{
	DECLARE_NATIVE_CLASS(Lit, Actor)

	public:
		const ClassDef	*GetLitType() const;
};

class APatrolPoint : public AActor
{
	DECLARE_NATIVE_CLASS(PatrolPoint, Actor)

	public:
		FNameNoInit		TargetState;
		bool			DeferChange;

		virtual void Serialize (FArchive &arc);
		bool CanTouch() const;
		void Touch(AActor *toucher);
};

class ACollateral : public AActor
{
	DECLARE_NATIVE_CLASS(Collateral, Actor)

	public:
		double		HitRadius;
		int			HitChance;

		const ClassDef	*GetCollateralType() const;
};

namespace ActorSpawnID
{
	typedef std::map<unsigned int, AActor *> ActorByKey;
	extern ActorByKey Actors;

	void Serialize(FArchive &arc);
}

#endif
