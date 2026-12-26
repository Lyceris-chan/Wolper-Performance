#pragma once

namespace Microsoft::WRL {
    template<typename T>
    class ComPtr {
    public:
        T* Get() const { return ptr_; }
        T** operator&() { return &ptr_; }
    private:
        T* ptr_ = nullptr;
    };
} // namespace Microsoft::WRL
