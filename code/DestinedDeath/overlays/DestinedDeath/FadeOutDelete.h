//---------------------------------------------------------
// PRAGMA & INCLUDES
//---------------------------------------------------------
#pragma once

#include "IRenderCallback.h"
#include "OverlayFramework.h"

//---------------------------------------------------------
// CLASS DEFINITION
//---------------------------------------------------------
class Example : public IRenderCallback
{
public:
    //-----------------------------------------------------
    // VIRTUAL OVERRIDES
    //-----------------------------------------------------
    void Setup() override;
    void Render() override;

private:


    //-----------------------------------------------------
    // DRAWING OBJECTS (Boxes)
    //-----------------------------------------------------
    OF::Box* blackBox;

    //-----------------------------------------------------
    // SELF DELETE AND EXIT
    //-----------------------------------------------------
    void SelfDeleteAndExit();
    int opacity = 0;
    int currentHPpreviousFrame;
    bool statsLoaded;
    int screenWidth;
    int screenHeight;
};