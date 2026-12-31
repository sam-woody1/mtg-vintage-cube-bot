#pragma once

#include <memory>
#include <utility>

template <class T>
class shared_value {
public:
    const T& operator*() const { return value_ ? *value_ : blank(); }
    const T* operator->() const { return &**this; }
    T& edit() {
        if (!value_) value_ = std::make_shared<T>();
        else if (value_.use_count() > 1) value_ = std::make_shared<T>(*value_);
        return *value_;
    }

private:
    static const T& blank() {
        static const T empty{};
        return empty;
    }
    std::shared_ptr<T> value_;
};
