#pragma once
class DetourTransaction {
public:
    enum class Threads { All };
    DetourTransaction(const char*,Threads){assert(false);}
    template<class T,class U> void Attach(T,U){assert(false);}
    bool Commit(){assert(false);return false;}
};
