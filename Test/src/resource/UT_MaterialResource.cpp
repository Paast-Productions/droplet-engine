#include <gtest/gtest.h>

#include <resource/types/MaterialResource.hpp>

using namespace Droplet;

TEST(MaterialResource, LoadsPipelineBindingsAndParametersFromMetaSettings)
{
    constexpr GUID vertexGUID = 12;
    constexpr GUID fragmentGUID = 34;
    constexpr GUID textureGUID = 56;

    nlohmann::json settings = nlohmann::json::object();
    settings[MaterialSettings::C_PIPELINE] = {
        {MaterialSettings::C_VERTEX_SHADER, vertexGUID},
        {MaterialSettings::C_FRAGMENT_SHADER, fragmentGUID}
    };
    settings[MaterialSettings::C_RESOURCES]["textureArr"] = {
        {MaterialSettings::C_RESOURCE_GUID, textureGUID},
        {MaterialSettings::C_RESOURCE_TYPE, static_cast<std::uint8_t>(StaticResourceType::Texture2D)}
    };
    settings[MaterialSettings::C_PARAMETERS]["roughness"] = 0.75f;

    const MaterialResource material(settings);

    EXPECT_EQ(material.GetShaders().vertex, vertexGUID);
    EXPECT_EQ(material.GetShaders().fragment, fragmentGUID);
    ASSERT_EQ(material.GetResources().size(), 1);
    EXPECT_EQ(material.GetResources().at("textureArr").type, StaticResourceType::Texture2D);
    EXPECT_EQ(material.GetResources().at("textureArr").guid, textureGUID);
    EXPECT_EQ(material.GetPrimaryTextureGUID(), textureGUID);
    EXPECT_FLOAT_EQ(material.GetParameters().at("roughness").get<float>(), 0.75f);
}

TEST(MaterialResource, DefaultsMissingOrInvalidSettings)
{
    nlohmann::json settings = {
        {MaterialSettings::C_PIPELINE, "invalid"},
        {MaterialSettings::C_RESOURCES, {{"textureArr", "invalid"}}},
        {MaterialSettings::C_PARAMETERS, std::vector<int>{1, 2, 3}}
    };

    const MaterialResource material(settings);

    EXPECT_EQ(material.GetShaders().vertex, C_INVALID_GUID);
    EXPECT_TRUE(material.GetResources().empty());
    EXPECT_TRUE(material.GetParameters().is_object());
    EXPECT_EQ(material.GetPrimaryTextureGUID(), C_INVALID_GUID);
}
