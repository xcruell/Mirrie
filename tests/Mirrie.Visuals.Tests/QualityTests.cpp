#include <CppUnitTest.h>

#include "QualityControl.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

TEST_CLASS(QualityTests)
{
public:
    // The load depends on the number of pixels, as with a real graphics card.
    TEST_METHOD(SlowCardsGetACoarserPicture)
    {
        constexpr PictureSize Screen{2560, 1440};
        QualityControl control;
        const auto run = [&](double fullLoad, double seconds) {
            for (double time = 0; time < seconds; time += 0.1)
            {
                const PictureSize size = control.InnerSize(Screen);
                const double pixels = static_cast<double>(size.width) * size.height / (2560.0 * 1440);
                control.Watch(0.1, 0.1 * fullLoad * pixels);
            }
            return control.InnerSize(Screen).height;
        };
        Assert::AreEqual(1440u, run(0.5, 10));
        const UINT slow = run(2, 10);
        Assert::IsTrue(slow < 1000 && slow > 600);
        // It has found its size and does not swing.
        Assert::AreEqual(slow, run(2, 20));
        Assert::AreEqual(1440u, run(0.2, 60));
        Assert::IsTrue(run(1000, 30) >= 500);
    }

    TEST_METHOD(ChoicesHaveTheirSizes)
    {
        constexpr PictureSize Large{3840, 2160};
        QualityControl control;
        Assert::IsTrue(PictureSize{2560, 1440} == control.InnerSize(Large));
        control.Choose(Quality::High);
        Assert::IsTrue(Large == control.InnerSize(Large));
        control.Choose(Quality::Saving);
        Assert::IsTrue(PictureSize{1280, 720} == control.InnerSize(Large));
        // Never larger than the window.
        Assert::IsTrue(PictureSize{300, 200} == control.InnerSize({300, 200}));
        Assert::IsTrue(PictureSize{1, 1} == control.InnerSize({1, 1}));
    }
};

} // namespace mirrie::tests
