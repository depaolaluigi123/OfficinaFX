// OfficinaFX - embedded logo and folder icon helpers. GPLv3.
#include <ofx/gui/Logo.h>

namespace ofx::gui
{
namespace
{
    // Must stay identical to docs/images/officinafx-icon.svg.
    const char* const kLogoSvg = R"svg(
    <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512">
      <title>OfficinaFX</title>
      <rect x="0" y="0" width="512" height="512" rx="112" fill="#22262c"/>
      <path d="M230.9,91.9 L234.5,61.2 L277.5,61.2 L281.1,91.9 L316.3,101.3 L334.8,76.5 L372.0,98.0 L359.8,126.4 L385.6,152.2 L414.0,140.0 L435.5,177.2 L410.7,195.7 L420.1,230.9 L450.8,234.5 L450.8,277.5 L420.1,281.1 L410.7,316.3 L435.5,334.8 L414.0,372.0 L385.6,359.8 L359.8,385.6 L372.0,414.0 L334.8,435.5 L316.3,410.7 L281.1,420.1 L277.5,450.8 L234.5,450.8 L230.9,420.1 L195.7,410.7 L177.2,435.5 L140.0,414.0 L152.2,385.6 L126.4,359.8 L98.0,372.0 L76.5,334.8 L101.3,316.3 L91.9,281.1 L61.2,277.5 L61.2,234.5 L91.9,230.9 L101.3,195.7 L76.5,177.2 L98.0,140.0 L126.4,152.2 L152.2,126.4 L140.0,98.0 L177.2,76.5 L195.7,101.3 Z" fill="#d9844a"/>
      <circle cx="256" cy="256" r="128" fill="#17191d"/>
      <circle cx="256" cy="256" r="128" fill="none" stroke="#30353d" stroke-width="6"/>
      <g fill="#7fb38a">
        <path d="M172,192 H246 V220 H200 V248 H236 V276 H200 V320 H172 Z"/>
        <path d="M264.0,192.0 L296.6,192.0 L302.0,207.9 L307.4,192.0 L340.0,192.0 L318.3,256.0 L340.0,320.0 L307.4,320.0 L302.0,304.1 L296.6,320.0 L264.0,320.0 L285.7,256.0 Z"/>
      </g>
    </svg>
)svg";
}

std::unique_ptr<juce::Drawable> createLogoDrawable()
{
    if (auto xml = juce::parseXML (juce::String::fromUTF8 (kLogoSvg)))
        return juce::Drawable::createFromSVG (*xml);
    return {};
}

juce::Image renderLogoImage (int size)
{
    juce::Image image (juce::Image::ARGB, size, size, true);
    if (auto logo = createLogoDrawable())
    {
        juce::Graphics g (image);
        logo->drawWithin (g, juce::Rectangle<float> (0.0f, 0.0f, (float) size, (float) size),
                          juce::RectanglePlacement::centred, 1.0f);
    }
    return image;
}
} // namespace ofx::gui
