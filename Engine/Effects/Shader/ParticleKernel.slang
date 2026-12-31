// Include it last, after the effect's spawn(slot, generation) and update(inout
// p, slot).

[shader("compute")]
[numthreads(CROWY_EFFECT_GROUP_WIDTH, 1, 1)]
void cs_step(uint slot: SV_DispatchThreadID) {
    if(slot >= effect.count)
        return;

    RWStructuredBuffer<Particle> particles = effect.particlesRW;
    if(effect.step == 0u) {
        Particle born = spawn(slot, 0u);
        if(born.lifeSteps != EventLife) {
            born.ageSteps =
                effectHash(effect.seed, slot, 0u, ParticleStaggerDraw) %
                max(born.lifeSteps, 1u);
        }
        particles[slot] = born;
        return;
    }

    Particle p = particles[slot];
    p.ageSteps += 1u;
    if(p.ageSteps >= p.lifeSteps) {
        particles[slot] = spawn(slot, p.generation + 1u);
        return;
    }

    update(p, slot);
    particles[slot] = p;
}
