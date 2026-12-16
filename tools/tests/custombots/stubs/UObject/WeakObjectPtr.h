#pragma once

template <typename T>
class TWeakObjectPtr
{
public:
    TWeakObjectPtr() = default;
    TWeakObjectPtr(T* In) : Ptr(In) {}

    T* Get() const { return Ptr; }
    TWeakObjectPtr& operator=(T* In)
    {
        Ptr = In;
        return *this;
    }

private:
    T* Ptr = nullptr;
};
