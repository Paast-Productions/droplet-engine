#include "Audio/AudioBus.hpp"
#include "Audio/AudioMixer.hpp"
#include "Audio/EffectFactory.hpp"
#include "Audio/Effect.hpp"
#include "Audio/AudioSystem.hpp"


using namespace Droplet::Audio;


Droplet::Audio::AudioBus::AudioBus(const std::string& p_name, uint64_t p_id, dalia::Engine* p_daliaEngine) 
	: m_name(p_name), m_id(p_id), m_daliaEngine(p_daliaEngine)
{
}

Droplet::Audio::AudioBus::~AudioBus()
{
}

void Droplet::Audio::AudioBus::SetActive(bool p_active)
{
	m_active = p_active;
}

bool Droplet::Audio::AudioBus::IsActive() const
{
	if (!m_active)
	{
		return false;
	}

	if (m_parent != nullptr)
	{
		return m_parent->IsActive();
	}

	return true;
}

void Droplet::Audio::AudioBus::SetVolume(float p_volume)
{
	m_volumeDb = std::clamp(p_volume, C_VOLUME_DECIBEL_MIN, C_VOLUME_DECIBEL_MAX);
	m_daliaEngine->SetBusVolumeDb(m_name.c_str(), m_volumeDb);
}

void Droplet::Audio::AudioBus::SetName(std::string p_name)
{
	m_name = p_name;
}

void Droplet::Audio::AudioBus::SetParent(AudioBus* p_audioBus)
{
	m_parent = p_audioBus;
}

AudioBus* Droplet::Audio::AudioBus::GetParent() const
{
	return m_parent;
}



void Droplet::Audio::AudioBus::RemoveChildBus(const AudioBus* p_audioBus)
{
	if (!p_audioBus)
	{
		throw std::invalid_argument("Cannot remove nullptr as a child audio bus");
	}

	if (p_audioBus == this)
	{
		throw std::runtime_error("Cannot remove audio bus, Audiobus is not a child of:'" + m_name + "'.");
	}

	auto iterator = std::find(m_children.begin(), m_children.end(), p_audioBus);

	if (iterator == m_children.end())
	{
		throw std::runtime_error("Cannot remove audiobus '" + p_audioBus->GetName() + "': Audio bus is not child of '" + m_name);
	}

	m_children.erase(iterator);

	// TODO: (AUDIO) Either add the child to the master bus, or just erase it totally
}

bool Droplet::Audio::AudioBus::IsDecendantOf(const AudioBus* p_audioBus) const
{
	AudioBus *parent = m_parent;

	while (parent != nullptr)
	{
		if (parent == p_audioBus)
		{
			return true;
		}
		parent = parent->GetParent();
	}
	return false;
}

const std::vector<AudioBus *> & AudioBus::GetChildren() const
{
	return m_children;
}

void Droplet::Audio::AudioBus::RenderUI()
{
#ifdef _EDITOR
	ZoneScoped;
	ZoneText(m_name.c_str(), m_name.size());
#endif
}

nlohmann::json Droplet::Audio::AudioBus::SerializeAudioBus()
{
	nlohmann::json busJson;

	busJson["name"] = m_name;
	busJson["active"] = m_active;
	busJson["volume"] = m_volumeDb;

	busJson["effects"] = nlohmann::json::array();

	for (int i = 0; i < MAX_EFFECTS; ++i)
	{
		if (m_effects[i])
		{
			busJson["effects"].push_back(m_effects[i]->Serialize());
			
		}
	}

	busJson["children"] = nlohmann::json::array();

	for (auto &child : m_children)
	{
		busJson["children"].push_back(child->SerializeAudioBus());
	}

	return busJson;
}

void Droplet::Audio::AudioBus::DeserializeAudioBus(const nlohmann::json &p_json)
{
	if (p_json.contains("name"))
	{
		m_name = p_json["name"];
	}
	if (p_json.contains("volumeDb"))
	{
		m_volumeDb = p_json["volumeDb"];
	}
	

	if (p_json.contains("effects"))
	{
		for (const auto& effectJson : p_json["effects"])
		{
			DeserializeEffect(effectJson);
		}
	}
}

void Droplet::Audio::AudioBus::DeserializeEffect(const nlohmann::json& p_json)
{
	if (!p_json.contains("type"))
	{
		return;
	}
	std::string type = p_json["type"];

	if (!p_json.contains("slot"))
	{
		return;
	}
	uint32_t slot = p_json["slot"];

	auto effect = EffectFactory::CreateEffect(type);
	effect->DeserializeImpl(p_json["data"]);
	AttachEffect(std::move(effect), slot);
}

Effect *Droplet::Audio::AudioBus::AttachEffect(const std::string &p_effectType)
{
	std::unique_ptr<Effect> effect = EffectFactory::CreateEffect(p_effectType);
	return AttachEffect(std::move(effect));
}

Effect *Droplet::Audio::AudioBus::AttachEffect(std::unique_ptr<Effect> p_effect, std::optional<uint32_t> p_effecSlot)
{
	ZoneScoped;

	if (!p_effect)
	{
		throw std::runtime_error("Cannot add a null effect");
	}

	uint32_t slot = MAX_EFFECTS + 1;

	bool foundSlot = false;

	if (!p_effecSlot.has_value())
	{
		for (uint32_t i = 0; i < MAX_EFFECTS; ++i)
		{
			if (!m_effects[i])
			{
				slot = i;
				break;
			}
		}
	}
	else
	{
		slot = p_effecSlot.value();

	}
	
	if (slot >= MAX_EFFECTS)
	{
		return nullptr;
	}

	if (m_effects[slot]) 
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, "effect slot occupied");
		return nullptr;
	}


	p_effect->SetSlot(slot);
	p_effect->SetOwner(this);

	if (!p_effect->IsStarted())
	{
		p_effect->Start();
	}

	if (!AudioSystem::GetInstance().AttachEffect(p_effect->GetEffectHandle(), m_name, slot))
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, "Could not attach effect:" + p_effect->GetEffectTypeName());
		return nullptr;
	}

	Effect *effectPtr = p_effect.get();

	m_effects[slot] = std::move(p_effect);

	return effectPtr;
}

void Droplet::Audio::AudioBus::RemoveEffect(Effect *p_effect)
{
	if (!p_effect)
	{
		return;
	}
	uint32_t slot = MAX_EFFECTS + 1;
	for (uint32_t i = 0; i < MAX_EFFECTS; ++i)
	{
		if (m_effects[i].get() == p_effect)
		{
			slot = i;
			break;
		}
	}

	if (slot >= MAX_EFFECTS)
	{
		return;
	}

	if (!Audio::AudioSystem::GetInstance().DetachEffect(p_effect->GetEffectHandle()))
	{
		return;
	}

	if (!Audio::AudioSystem::GetInstance().DestroyEffect(p_effect->GetEffectHandle()))
	{
		return;
	}

	m_effects[slot].reset();
	m_effects[slot] = nullptr;

}

void Droplet::Audio::AudioBus::RemoveEffect(uint32_t p_slot)
{
	if (p_slot >= MAX_EFFECTS)
	{
		return;
	}

	if (!m_effects[p_slot])
	{
		return;
	}

	if (!AudioSystem::GetInstance().DetachEffect(m_effects[p_slot]->GetEffectHandle()))
	{
		return;
	}

	if (!Audio::AudioSystem::GetInstance().DestroyEffect(m_effects[p_slot]->GetEffectHandle()))
	{
		return;
	}

	m_effects[p_slot].reset();
	m_effects[p_slot] = nullptr;
}

void Droplet::Audio::AudioBus::MoveEffect(uint32_t p_fromSlot, uint32_t p_toSlot)
{

	if (p_fromSlot >= MAX_EFFECTS || p_toSlot >= MAX_EFFECTS)
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Error, "Out of bounds slots");
		return;
	}

	if (p_fromSlot == p_toSlot)
	{
		Droplet::Debug::Log(Droplet::Debug::LogType::Warning, "Same slot type");
		return;
	}

	if (!m_effects[p_fromSlot])
	{
		//can't move nullptr;
		return;
	}

	if (p_toSlot >= MAX_EFFECTS)
	{
		return;
	}

	if (!m_effects[p_toSlot]) // The slot was empty
	{
		if (!AudioSystem::GetInstance().DetachEffect(m_effects[p_fromSlot]->GetEffectHandle()))
		{
			std::cout << "Could not detach effect" << std::endl;
			return;
		}
		m_effects[p_toSlot] = std::move(m_effects[p_fromSlot]);
		if (!AudioSystem::GetInstance().AttachEffect(m_effects[p_toSlot]->GetEffectHandle(),m_name,p_toSlot))
		{
			std::cout << "Could not attach effect after detaching" << std::endl;
			return;
		}
		m_effects[p_toSlot]->SetSlot(p_toSlot);
	}
	else // Slot was not empty, switch places on the effects
	{
		Effect *fromEffect = m_effects[p_fromSlot].get();
		Effect *toEffect = m_effects[p_toSlot].get();

		if (!AudioSystem::GetInstance().DetachEffect(fromEffect->GetEffectHandle()))
		{
			std::cout << "Could not detach effect" << std::endl;
			return;
		}
		if (!AudioSystem::GetInstance().DetachEffect(toEffect->GetEffectHandle()))
		{
			std::cout << "Could not detach effect" << std::endl;
			return;
		}

		if (!AudioSystem::GetInstance().AttachEffect(fromEffect->GetEffectHandle(), m_name, p_toSlot))
		{
			std::cout << "Could not attach effect after detaching" << std::endl;
			return;
		}

		if (!AudioSystem::GetInstance().AttachEffect(toEffect->GetEffectHandle(), m_name, p_fromSlot))
		{
			std::cout << "Could not attach effect after detaching" << std::endl;
			return;
		}

		m_effects[p_fromSlot].swap(m_effects[p_toSlot]);

		m_effects[p_fromSlot]->SetSlot(p_fromSlot);
		m_effects[p_toSlot]->SetSlot(p_toSlot);
	}
	
}

Effect *Droplet::Audio::AudioBus::GetEffect(uint32_t p_slot)
{
	return m_effects[p_slot].get();
}
