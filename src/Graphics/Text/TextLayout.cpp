#include "Text/TextLayout.hpp"

Droplet::Graphics::Text::TextLayoutResult Droplet::Graphics::Text::BuildTextLayout(const FontResource &p_font,
	const std::string_view &p_text, float p_emSize, TextAlignment p_alignment, TextAlignment p_anchorX,
	float p_characterSpacingModifier, float p_lineHeightModifier)
{
	ZoneScopedN("Text / Layout")
	
	glm::vec2 minBounds{std::numeric_limits<float>::max()};
	glm::vec2 maxBounds{std::numeric_limits<float>::lowest()};
	
	const FontResource::SlugFontHeader& fontHeader = p_font.GetFontHeader();
	
	const float unitsPerEm = static_cast<float>(fontHeader.unitsPerEm);
	float fontScale = p_emSize / unitsPerEm;
	const float lineHeight = (static_cast<float>(fontHeader.ascent - fontHeader.descent + fontHeader.lineGap) * fontScale) * p_lineHeightModifier;
	
	TextLayoutResult result{};
	
	std::vector<uint32_t> codePoints = DecodeUTF8(p_text);
	result.instances.reserve(codePoints.size());
	
	struct LineBounds
	{
		float minX = 0.0f;
		float maxX = 0.0f;
	};
	std::vector<LineBounds> lineBounds;
	
	float linePenX = 0.0f;
	float lineMinX = std::numeric_limits<float>::max();
	float lineMaxX = std::numeric_limits<float>::lowest();
	bool hasVisibleGlyphs = false;
	
	auto FinishLine = [&]()
	{
		lineBounds.push_back({
			hasVisibleGlyphs ? lineMinX : 0.0f,
			hasVisibleGlyphs ? lineMaxX : 0.0f
		});
		
		linePenX = 0.0f;
		lineMinX = std::numeric_limits<float>::max();
		lineMaxX = std::numeric_limits<float>::lowest();
		hasVisibleGlyphs = false;
	};
	
	for (uint32_t codePoint : codePoints)
	{
		if (codePoint == U'\n')
		{
			FinishLine();
			continue;
		}

		const FontResource::SlugGlyph* glyph = p_font.GetGlyph(codePoint);
		
		float advanceWidth = 0.0f;
		float width = 0.0f;
		float xMin = 0.0f;
		bool shouldRender = false;
		
		if (!glyph)
		{
			advanceWidth = unitsPerEm * 0.6f;
			width = unitsPerEm * 0.5f;
			
			xMin = (advanceWidth - width) * 0.5f;
			shouldRender = true;
		}
		else
		{
			advanceWidth = static_cast<float>(glyph->advanceWidth);
			if (glyph->bandCount > 0 && glyph->bandDimX > 0 && glyph->bandDimY > 0)
			{
				width = static_cast<float>(glyph->width);
				xMin = static_cast<float>(glyph->xMin);
				shouldRender = true;
			}
		}
		
		if (shouldRender)
		{
			const float left = linePenX + xMin * fontScale;
			const float right = left + width * fontScale;
			
			lineMinX = std::min(lineMinX, left);
			lineMaxX = std::max(lineMaxX, right);
			
			hasVisibleGlyphs = true;
		}
		linePenX += advanceWidth * fontScale * p_characterSpacingModifier;
	}
	FinishLine();
	
	float blockWidth = 0.0f;
	for (const LineBounds& line : lineBounds)
	{
		const float width = line.maxX - line.minX;
		blockWidth = std::max(blockWidth, width);
	}
	
	float anchorOffset = 0.0f;
	switch (p_anchorX)
	{
	case TextAlignment::Left:
		anchorOffset = 0.0f;
		break;
		
	case TextAlignment::Center:
		anchorOffset = -blockWidth * 0.5f;
		break;
		
	case TextAlignment::Right:
		anchorOffset = -blockWidth;
		break;
	}
	
	std::vector<float> lineOffsets;
	lineOffsets.reserve(lineBounds.size());
	for (const LineBounds& line : lineBounds)
	{
		const float lineWidth = line.maxX - line.minX;
		float alignmentOffset = 0.0f;
		switch (p_alignment)
		{
		case TextAlignment::Left:
			alignmentOffset = 0.0f;
			break;
			
		case TextAlignment::Center:
			alignmentOffset = (blockWidth - lineWidth) * 0.5f;
			break;
			
		case TextAlignment::Right:
			alignmentOffset = blockWidth - lineWidth;
			break;
		}
		
		const float offset = -line.minX + alignmentOffset + anchorOffset;
		lineOffsets.push_back(offset);
	}
	
	glm::vec2 pen{lineOffsets[0], 0.0f};
	int currentLine = 0;
	for (uint32_t codePoint : codePoints)
	{
		if (codePoint == U'\n')
		{
			pen.x = lineOffsets[++currentLine];
			pen.y -= lineHeight;
			continue;
		}
		
		const FontResource::SlugGlyph* glyph = p_font.GetGlyph(codePoint);
		
		float advanceWidth = 0.0f;
		float width = 0.0f;
		float height = 0.0f;
		
		float xMin = 0.0f;
		float yMin = 0.0f;
		
		bool shouldRender = false;
		Common::GlyphInstance instance{};
		
		if (!glyph)
		{
			advanceWidth = unitsPerEm * 0.6f;
			
			width = unitsPerEm * 0.5f;
			height = unitsPerEm * 0.7f;
			
			xMin = (advanceWidth - width) * 0.5f;
			yMin = 0.0f;
			
			shouldRender = true; // We want to render a "missing char" glyph
		}
		else
		{
			advanceWidth = static_cast<float>(glyph->advanceWidth);
			
			if (glyph->bandCount > 0 && glyph->bandDimX > 0 && glyph->bandDimY > 0)
			{
				width = static_cast<float>(glyph->width);
				height = static_cast<float>(glyph->height);
			
				xMin = static_cast<float>(glyph->xMin);
				yMin = static_cast<float>(glyph->yMin);
			
				instance.glyphBandScale = {
					width,
					height,
					width / static_cast<float>(glyph->bandDimX),
					height / static_cast<float>(glyph->bandDimY)
				};
				instance.bandMaxTexCoords = {
					glyph->bandCount - 1,
					glyph->bandCount - 1,
					glyph->bandsTexCoordX,
					glyph->bandsTexCoordY
				};
			
				shouldRender = true;
			}
		}
		
		if (shouldRender)
		{
			const float quadWidth = width * fontScale;
			const float quadHeight = height * fontScale;
			
			const float glyphX = pen.x + xMin * fontScale;
			const float glyphY = pen.y + yMin * fontScale;
			
			instance.scaleBias = {
				quadWidth,
				quadHeight,
				glyphX + quadWidth * 0.5f,
				glyphY + quadHeight * 0.5f
			};
			
			const glm::vec2 halfSize = glm::vec2(instance.scaleBias) * 0.5f;
			const glm::vec2 center = glm::vec2(instance.scaleBias.z, instance.scaleBias.w);
			
			minBounds = glm::min(minBounds, center - halfSize);
			maxBounds = glm::max(maxBounds, center + halfSize);
			
			result.instances.push_back(instance);
		}
		
		pen.x += advanceWidth * fontScale * p_characterSpacingModifier;
	}
	
	if (!result.instances.empty())
	{
		result.minBounds = minBounds;		
		result.maxBounds = maxBounds;		
	}
	else
	{
		result.minBounds = glm::vec2(0.0f);
		result.maxBounds = glm::vec2(0.0f);
	}
	
	return result;
}

std::vector<std::uint32_t> Droplet::Graphics::Text::DecodeUTF8(const std::string_view &p_text)
{
	constexpr uint32_t REPLACEMENT_CHARACTER = 0xFFFD;
	
	std::vector<std::uint32_t> codePoints;

	for (std::size_t i = 0; i < p_text.size();)
	{
		const auto first = static_cast<std::uint8_t>(p_text[i]);

		std::uint32_t codePoint = 0;
		std::size_t length = 0;

		if (first < 0x80)
		{
			codePoint = first;
			length = 1;
		}
		else if ((first & 0xE0) == 0xC0)
		{
			codePoint = first & 0x1F;
			length = 2;
		}
		else if ((first & 0xF0) == 0xE0)
		{
			codePoint = first & 0x0F;
			length = 3;
		}
		else if ((first & 0xF8) == 0xF0)
		{
			codePoint = first & 0x07;
			length = 4;
		}
		else
		{
			codePoints.push_back(REPLACEMENT_CHARACTER);
			++i;
			continue;
		}

		if (length> p_text.size() - i)
		{
			codePoints.push_back(REPLACEMENT_CHARACTER);
			++i;
			continue;
		}

		bool valid = true;
		
		for (std::size_t j = 1; j < length; ++j)
		{
			const auto byte = static_cast<std::uint8_t>(p_text[i + j]);

			if ((byte & 0xC0) != 0x80)
			{
				valid = false;
				break;
			}

			codePoint = (codePoint << 6) | (byte & 0x3F);
		}

		if (!valid ||
			(length == 2 && codePoint < 0x80) ||
			(length == 3 && codePoint < 0x800) ||
			(length == 4 && codePoint < 0x10000) ||
			(codePoint >= 0xD800 && codePoint <= 0xDFFF) ||
			codePoint > 0x10FFFF)
		{
			codePoints.push_back(REPLACEMENT_CHARACTER);
			++i;
			continue;
		}

		codePoints.push_back(codePoint);
		i += length;
	}

	return codePoints;
}
