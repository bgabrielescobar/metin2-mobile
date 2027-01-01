#pragma once
#include "CombatPetRules.h"
#include <string>

class CCombatPetSystem {
public:
    explicit CCombatPetSystem(LPCHARACTER owner);
    ~CCombatPetSystem();
    void Tick();
    void Save();
    void Command(const char* argument);
    void Engage(LPCHARACTER victim, bool playerAction = true);
    void AwardExp(int baseExp);
    bool ReceiveDamage(LPCHARACTER attacker, int damage, bool transferred = false);
    int ProtectOwner(LPCHARACTER attacker, int damage);
    void EnterPVP();
    void SendSnapshot(bool open = false);
    void OnKill(LPCHARACTER victim);
    void PetDestroyed(LPCHARACTER pet);
    bool HasActivePet() const { return m_pet && m_active >= 0 && !m_states[m_active].recoverAt; }
    static int FilterWeaken(LPCHARACTER attacker, int damage);
    static bool CanAttack(LPCHARACTER attacker, LPCHARACTER victim);
    static void MonsterDefeated(LPCHARACTER victim, LPCHARACTER creditedOwner);

private:
    bool Load();
    int Flag(const std::string& key) const;
    void SetFlag(const std::string& key, int value);
    bool Fighting() const;
    bool PVEAllowed() const;
    bool ValidTarget(LPCHARACTER target) const;
    void Summon(int role);
    void Unsummon();
    void MoveToward(LPCHARACTER target, int distance);
    bool Skill(int slot, bool automatic);
    void Hit(LPCHARACTER target, int percent);
    void Heal(LPCHARACTER target, int percent);
    void Upgrade(int role, int skill, int expected);
    void StartTrial();
    void ResumeTrial();
    void NextTrial();
    void TrialWon(LPCHARACTER victim);
    void ReturnFromTrial();
    void Claim();
    void QA(const std::string& action, int value);

    LPCHARACTER m_owner;
    LPCHARACTER m_pet = nullptr;
    LPEVENT m_event;
    std::array<combat_pet::State, 5> m_states;
    int m_active = -1;
    DWORD m_target = 0;
    DWORD m_trialBoss = 0;
    int m_trialSpawnAt = 0;
    int m_lastSecond = 0, m_lastSave = 0, m_lastSend = 0;
    int m_lastInput = 0, m_participated = 0;
    std::uint32_t m_nextAttack = 0;
    int m_pvpUntil = 0, m_corpseUntil = 0;
    int m_guardUntil = 0, m_guardRank = 0, m_redirectUntil = 0, m_redirectRank = 0;
    int m_tauntUntil = 0;
    DWORD m_tauntTarget = 0;
    int m_frenzyUntil = 0, m_frenzyRank = 0, m_shield = 0, m_shieldUntil = 0;
    DWORD m_bleedTarget = 0, m_hotTarget = 0;
    int m_bleedTicks = 0, m_bleedRank = 0, m_nextBleed = 0;
    int m_hotTicks = 0, m_hotRank = 0, m_nextHot = 0;
    bool m_loaded = false, m_uiOpen = false;
};
