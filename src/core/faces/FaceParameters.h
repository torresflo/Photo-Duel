#pragma once

struct FaceParameters
{
    bool analyzesFaces = true;
    bool judgesSharpnessOnFaces = true;
    bool flagsClosedEyes = true;
    int closedEyesOpeningPercent = 65;

    bool operator==(const FaceParameters&) const = default;
};
