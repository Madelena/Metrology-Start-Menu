// =============================================================================
// POWER MENU TESTS
// =============================================================================
// Tests which choices the mod's own power menu offers; included by run.cpp.


// POWER CHOICE TEST
// Checks that PowerChoices lists Windows 11's power menu in its order, with
// Hibernate and the Update and choices only when their state asks.
TEST(PowerChoices_FollowWindowsOrder) {
    using V = std::vector<int>;
    CHECK(PowerChoices({}) == V({kPowerSleep, kPowerShutDown, kPowerRestart}));
    CHECK(PowerChoices({false, false, false}) ==
          V({kPowerShutDown, kPowerRestart}));
    CHECK(PowerChoices({true, true, true}) ==
          V({kPowerSleep, kPowerHibernate, kPowerUpdateShutDown,
             kPowerShutDown, kPowerUpdateRestart, kPowerRestart}));
    CHECK(PowerChoices({false, true, false}) ==
          V({kPowerHibernate, kPowerShutDown, kPowerRestart}));
}
