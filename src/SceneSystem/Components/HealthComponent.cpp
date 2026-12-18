#include "HealthComponent.hpp"

#include <algorithm>
#include <cmath>

#include <ImGui/imgui.h>

namespace Droplet::Scene
{
    void HealthComponent::StartImpl()
    {
        m_maxHealth = std::max(0.0f, m_maxHealth);
        m_health = std::clamp(m_health, 0.0f, m_maxHealth);

        m_maxHullIntegrity = std::max(0.0f, m_maxHullIntegrity);
        m_hullIntegrity = std::clamp(m_hullIntegrity, 0.0f, m_maxHullIntegrity);
    }

    void HealthComponent::UpdateImpl()
    {
        // No per-frame logic is currently required.
    }

    void HealthComponent::TakeDamage(float p_amount)
    {
        if (!std::isfinite(p_amount) || p_amount <= 0.0f)
        {
            return;
        }

        
        p_amount = p_amount * (2 - (m_hullIntegrity / 100));
        
        m_health = std::max(0.0f, m_health - p_amount);
    }

    void HealthComponent::TakeDamageHullIntergrity(float p_amount)
    {
        if (!std::isfinite(p_amount) || p_amount <= 0.0f)
        {
            return;
        }

        m_hullIntegrity = std::max(0.0f, m_hullIntegrity - p_amount);
    }
    void HealthComponent::Heal(float p_amount)
    {
        if (!std::isfinite(p_amount) || p_amount <= 0.0f)
        {
            return;
        }

        m_health = std::min(m_maxHealth, m_health + p_amount);
    }

    void HealthComponent::RenderUIImpl()
    {
#ifdef _EDITOR
        ImGui::DragFloat("Health", &m_health, 1.0f, 0.0f, m_maxHealth);
        ImGui::DragFloat("Max Health", &m_maxHealth, 1.0f, 0.0f);

        // Keep health valid if either value is changed in the editor.
        m_maxHealth = std::max(0.0f, m_maxHealth);
        m_health = std::clamp(m_health, 0.0f, m_maxHealth);

        const float fraction = m_maxHealth > 0.0f
            ? m_health / m_maxHealth
            : 0.0f;

        ImGui::ProgressBar(fraction, ImVec2(-1.0f, 0.0f));


        ImGui::DragFloat("Hull Integrity", &m_hullIntegrity, 1.0f, 0.0f, m_maxHullIntegrity);
        ImGui::DragFloat("Max Hull Integrity", &m_maxHullIntegrity, 1.0f, 0.0f);

        m_maxHullIntegrity = std::max(0.0f, m_maxHullIntegrity);
        m_hullIntegrity = std::clamp(m_hullIntegrity, 0.0f, m_maxHullIntegrity);

        const float fractionHullIntegrity = m_maxHullIntegrity > 0.0f
            ? m_hullIntegrity / m_maxHullIntegrity
            : 0.0f;

        ImGui::ProgressBar(fractionHullIntegrity, ImVec2(-1.0f, 0.0f));
#endif
    }

    nlohmann::json HealthComponent::SerializeImpl()
    {
        return {
            {"health", m_health},
            {"maxHealth", m_maxHealth},
            { "hullIntegrity", m_hullIntegrity },
            { "maxHullIntegrity", m_maxHullIntegrity }

        };
    }

    void HealthComponent::DeserializeImpl(const nlohmann::json p_compJson)
    {
        if (p_compJson.contains("maxHealth"))
        {
            m_maxHealth = p_compJson["maxHealth"];
        }
        m_maxHealth = std::max(0.0f, m_maxHealth);

        if (p_compJson.contains("health"))
        {
            m_health = p_compJson["health"];
        }
        m_health = std::clamp(m_health, 0.0f, m_maxHealth);


        m_maxHullIntegrity = p_compJson.value("maxHullIntegrity", 100.0f);
        m_maxHullIntegrity = std::max(0.0f, m_maxHullIntegrity);

        m_hullIntegrity = p_compJson.value("hullIntegrity", m_maxHullIntegrity);
        m_hullIntegrity = std::clamp(m_hullIntegrity, 0.0f, m_maxHullIntegrity);
    }
}