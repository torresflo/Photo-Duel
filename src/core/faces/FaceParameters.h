#pragma once

struct FaceParameters
{
    bool analyzesFaces = true;
    bool judgesSharpnessOnFaces = true;
    bool flagsClosedEyes = false;
    int closedEyesOpeningPercent = 10;

    bool operator==(const FaceParameters&) const = default;
};
