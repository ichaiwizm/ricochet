#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Core/JobSystem.h>
#include <vector>

namespace sm {

// Pour les essais (`Simulation::renforts` négatif) : le travail de Jolt découpé comme pour plusieurs cœurs, mais fait par un seul, le dernier prêt d'abord.
// why: deux tâches que rien n'ordonne donnent presque toujours le même résultat sur plusieurs cœurs ; l'écart n'arrivait qu'à une explosion sur dix. Ici, si l'ordre compte, cela se voit à tous les coups.
class Envers final : public JPH::JobSystem {
public:
    int GetMaxConcurrency() const override { return 4; }
    JPH::JobHandle CreateJob(const char* nom, JPH::ColorArg c, const JobFunction& f, JPH::uint32 attend) override {
        JPH::JobHandle t(new Job(nom, c, this, f, attend)); if (!attend) QueueJob(t.GetPtr()); return t;
    }
    void CreateJobs(const char* nom, JPH::ColorArg c, const JobFunction& f, JPH::JobHandle* l, JPH::uint32 n, JPH::uint32 attend) override { for (JPH::uint32 i = 0; i < n; ++i) l[i] = CreateJob(nom, c, f, attend); }
    Barrier* CreateBarrier() override { return &rien_; }
    void DestroyBarrier(Barrier*) override {}
    void WaitForJobs(Barrier*) override { while (!prets_.empty()) { Job* t = prets_.back(); prets_.pop_back(); t->Execute(); t->Release(); } }

protected:
    void QueueJob(Job* t) override { t->AddRef(); prets_.push_back(t); }
    void QueueJobs(Job** l, JPH::uint n) override { for (JPH::uint i = 0; i < n; ++i) QueueJob(l[i]); }
    void FreeJob(Job* t) override { delete t; }

private:
    struct Rien final : Barrier { void AddJob(const JPH::JobHandle&) override {} void AddJobs(const JPH::JobHandle*, JPH::uint) override {} void OnJobFinished(Job*) override {} } rien_;
    std::vector<Job*> prets_;
};

}
