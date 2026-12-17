#include "PrecisionAPI.h"
#include "Runtime.h"
#include <RE/B/BShkbAnimationGraph.h>
#include <RE/H/hkClass.h>
#include <RE/H/hkaAnimationBinding.h>
#include <RE/H/hkbBehaviorGraph.h>
#include <RE/H/hkbClipGenerator.h>
#include <algorithm>

namespace pld
{
	namespace
	{
		using namespace PRECISION_API;

		bool annotated(RE::Actor& actor)
		{
			RE::BSAnimationGraphManagerPtr manager;
			if (!actor.Is3DLoaded() || !actor.GetAnimationGraphManager(manager) || !manager)
				return false;
			auto& data = manager->GetRuntimeData();
			const RE::BSSpinLockGuard guard(data.updateLock);
			if (data.activeGraph >= manager->graphs.size())
				return false;
			const auto& graph = manager->graphs[data.activeGraph];
			if (!graph || !graph->behaviorGraph || !graph->behaviorGraph->activeNodes)
				return false;
			for (const auto& node : *graph->behaviorGraph->activeNodes) {
				const auto* type = node.nodeClone ? node.nodeClone->GetClassType() : nullptr;
				if (!type || !type->name || std::string_view(type->name) != "hkbClipGenerator")
					continue;
				const auto* clip = static_cast<const RE::hkbClipGenerator*>(node.nodeClone);
				auto* animation = clip->binding ? clip->binding->animation.get() : nullptr;
				if (!animation || animation->annotationTracks.empty())
					continue;
				for (const auto& marker : animation->annotationTracks[0].annotations) {
					const auto* text = marker.text.c_str();
					if (text && inFrame(text, marker.time, clip->localTime))
						return true;
				}
			}
			return false;
		}

		bool dodging(RE::Actor& actor)
		{
			static const RE::BSFixedString active("bIframeActive"), inside("bInIframe");
			bool a{}, b{};
			return actor.IsGhost() ||
			       (actor.GetGraphVariableBool(active, a) && a && actor.GetGraphVariableBool(inside, b) && b) ||
			       annotated(actor);
		}

		bool covered(RE::Actor& actor, Region region)
		{
			using Slot = RE::BIPED_OBJECTS;
			const auto& biped = actor.GetBiped(false);
			if (!biped)
				return false;
			auto worn = [&](Slot::BIPED_OBJECT slot) {
				auto* item = biped->objects[slot].item;
				auto* armor = item ? item->As<RE::TESObjectARMO>() : nullptr;
				return armor && armor->GetArmorRating() > 0;
			};
			switch (region) {
			case Region::Head:
				return worn(Slot::kHead) || worn(Slot::kHair);
			case Region::Neck:
			case Region::Torso:
				return worn(Slot::kBody);
			case Region::LeftArm:
			case Region::RightArm:
				return worn(Slot::kHands) || worn(Slot::kForearms);
			case Region::LeftLeg:
			case Region::RightLeg:
				return worn(Slot::kFeet) || worn(Slot::kCalves);
			case Region::Tail:
				return worn(Slot::kTail);
			default:
				return false;
			}
		}

		struct Contact
		{
			RE::Actor* actor{};
			const Bucket* bucket{};
			Target target{};
		};

		Contact contact(const PrecisionHitData& hit, const Plan& plan)
		{
			if (!plan.settings.enabled || !hit.target || !hit.hitRigidBody)
				return {};
			const auto* name = hit.hitRigidBody->name.c_str();
			if (!name || !*name)
				return {};
			auto* actor = hit.target->As<RE::Actor>();
			if (!actor || actor->IsDead())
				return {};
			const auto target = actor->IsPlayerRef() ? Target::Player :
			                                           (actor->IsPlayerTeammate() ? Target::Teammate : Target::NPC);
			if (!plan.settings.targets[static_cast<std::size_t>(target)].enabled)
				return {};
			std::string_view raceID;
			Region region = Region::Other;
			if (plan.settings.automatic) {
				if (const auto* race = actor->GetRace()) {
					if (const auto* id = race->GetFormEditorID())
						raceID = id;
					if (const auto* data = race->bodyPartData) {
						using Limb = RE::BGSBodyPartDefs::LIMB_ENUM;
						const auto matches = [&](Limb part) {
							const auto* entry = data->parts[part];
							return entry && entry->targetName.c_str() && std::string_view(name) == entry->targetName.c_str();
						};
						if (matches(Limb::kHead))
							region = Region::Head;
						else if (matches(Limb::kTorso))
							region = Region::Torso;
					}
				}
				region = runtime().discoveries.observe(raceID, name, region);
			}
			const auto* bucket = plan.resolve(raceID, name, region);
			if (!bucket)
				return {};
			return { actor, bucket, target };
		}

		PreHitCallbackReturn before(const PrecisionHitData& hit) noexcept
		{
			PreHitCallbackReturn result;
			try {
				auto& state = runtime();
				const auto plan = state.current.load();
				if (!plan)
					return result;
				const auto [actor, bucket, target] = contact(hit, *plan);
				if (!actor)
					return result;
				const auto& zone = plan->settings.zones[static_cast<std::size_t>(bucket->region)];
				const float value = multiplier(plan->settings, *bucket, target,
					zone.armoredOverride && covered(*actor, bucket->region));
				if (value == 1.f)
					return result;
				PreHitModifier mod{};
				mod.modifierOperation = PreHitModifier::ModifierOperation::Multiplicative;
				mod.modifierType = PreHitModifier::ModifierType::Damage;
				mod.modifierValue = value;
				result.modifiers.push_back(mod);
				if (plan->settings.diagnostics)
					++state.modified;
			} catch (...) {
				spdlog::error("PLD skipped damage modifier");
			}
			return result;
		}

		void after(const PrecisionHitData& hit, const RE::HitData& vanilla) noexcept
		{
			try {
				auto& state = runtime();
				const auto plan = state.current.load();
				if (!plan || !plan->settings.spells || !hit.attacker)
					return;
				const auto [actor, bucket, target] = contact(hit, *plan);
				if (!actor || bucket->effects.empty())
					return;
				using Flag = RE::HitData::Flag;
				Hit context{};
				context.weapon = vanilla.weapon ? static_cast<std::size_t>(vanilla.weapon->GetWeaponType()) : 0;
				if (context.weapon >= weaponNames.size())
					context.weapon = weaponNames.size() - 1;
				context.blocked = vanilla.flags.any(Flag::kBlocked, Flag::kBlockWithWeapon);
				context.critical = vanilla.flags.any(Flag::kCritical);
				context.power = vanilla.flags.any(Flag::kPowerAttack);
				bool checked = false;
				RE::MagicCaster* caster = nullptr;
				for (const auto i : bucket->effects) {
					const auto& binding = state.bindings[i];
					context.keywordMatch = !binding.keywords.empty() && vanilla.weapon &&
					                       !vanilla.weapon->IsHandToHandMelee() &&
					                       std::ranges::any_of(binding.keywords, [&](auto* key) { return vanilla.weapon->HasKeyword(key); });
					if (!eligible(plan->settings, *bucket, target, state.rules[i], context))
						continue;
					if (!checked) {
						checked = true;
						context.dodging = plan->settings.protectDodges && dodging(*actor);
						if (context.dodging) {
							if (plan->settings.diagnostics)
								++state.avoided;
							return;
						}
						caster = hit.attacker->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
						if (!caster)
							return;
					}
					if (!binding.spell || actor->IsDead())
						continue;
					caster->CastSpellImmediate(binding.spell, false, actor, 1.f, false, 0, nullptr);
					if (plan->settings.diagnostics)
						++state.casts;
				}
			} catch (...) {
				spdlog::error("PLD skipped post-hit effects");
			}
		}
	}

	bool registerCombat()
	{
		auto* api = static_cast<IVPrecision4*>(RequestPluginAPI(InterfaceVersion::V4));
		if (!api) {
			spdlog::error("Precision API v4 unavailable. PLD combat disabled.");
			return false;
		}
		const auto handle = SKSE::GetPluginHandle();
		if (api->AddPreHitCallback(handle, before) != APIResult::OK) {
			spdlog::error("Precision declined PLD pre-hit callback");
			return false;
		}
		if (api->AddPostHitCallback(handle, after) != APIResult::OK) {
			api->RemovePreHitCallback(handle);
			spdlog::error("Precision declined PLD post-hit callback");
			return false;
		}
		spdlog::info("Precision v4 combat callbacks registered");
		return true;
	}
}
