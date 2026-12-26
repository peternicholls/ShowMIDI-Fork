// SPDX-License-Identifier: GPL-3.0-or-later
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>

class SolidContent final : public juce::Component
{
    void paint (juce::Graphics& graphics) override
    {
        graphics.fillAll (juce::Colour (0xffe02030));
    }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::DocumentWindow window ("Snapshot test", juce::Colours::black,
                                 juce::DocumentWindow::closeButton);
    window.setContentOwned (new SolidContent(), true);
    window.setSize (240, 160);
    window.setVisible (true);
    if (window.getPeer() == nullptr)
        return 1;

    const auto image = juce::createSnapshotOfNativeWindow (window.getPeer()->getNativeHandle());
    if (! image.isValid() || image.getWidth() < 100 || image.getHeight() < 100)
        return 2;
    const auto pixel = image.getPixelAt (image.getWidth() / 2, image.getHeight() / 2);
    std::cout << "snapshot " << image.getWidth() << "x" << image.getHeight()
              << " center=" << pixel.toDisplayString (true) << std::endl;
    window.setVisible (false);
    return pixel.getRed() > 200 && pixel.getGreen() < 60 && pixel.getBlue() < 80 ? 0 : 3;
}
