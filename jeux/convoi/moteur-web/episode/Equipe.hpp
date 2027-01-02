#pragma once
// Quelques fils qui se partagent un travail coupé en morceaux. Qui fait quel morceau change d'une fois à l'autre : le résultat n'en doit rien savoir.
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace ep {
class Equipe {
public:
    explicit Equipe(int aides = -1) { if (aides < 0) aides = std::clamp(int(std::thread::hardware_concurrency()) / 2 - 1, 0, 3); for (int i = 0; i < aides; ++i) fils_.emplace_back([this] { servir(); }); }
    ~Equipe() { { std::lock_guard l(m_); fin_ = true; } va_.notify_all(); for (auto& f : fils_) f.join(); }
    void faire(int n, const std::function<void(int)>& f) {
        if (n <= 0) return; if (fils_.empty() || n < 3) { for (int i = 0; i < n; ++i) f(i); return; }
        { std::lock_guard l(m_); f_ = &f; n_ = n; suivant_ = 0; dehors_ = int(fils_.size()); ++tour_; } va_.notify_all();
        for (int i; (i = suivant_++) < n;) f(i);
        std::unique_lock l(m_); fait_.wait(l, [&] { return dehors_ == 0; });
    }
private:
    void servir() {
        unsigned vu = 0; std::unique_lock l(m_);
        for (;;) { va_.wait(l, [&] { return fin_ || tour_ != vu; }); if (fin_) return; vu = tour_; auto* f = f_; const int n = n_; l.unlock(); for (int i; (i = suivant_++) < n;) (*f)(i); l.lock(); if (--dehors_ == 0) fait_.notify_one(); }
    }
    std::vector<std::thread> fils_; std::mutex m_; std::condition_variable va_, fait_; const std::function<void(int)>* f_ = nullptr; int n_ = 0, dehors_ = 0; std::atomic<int> suivant_{0}; unsigned tour_ = 0; bool fin_ = false;
};
}  // namespace ep
