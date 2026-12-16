#pragma once

class UObject
{
};

class AFortPawn : public UObject
{
public:
    bool bIsDying = false;
    bool bDead = false;
    bool IsDead() const { return bDead; }
};
