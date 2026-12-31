#include "inspection_schedule.hpp"

int main() {
    using namespace vise_menu::test_cues;
    const auto scenario = parse("150:world_time/noon_12_00;460:veh_spawner/sample_spawn_and_enter;3000:veh_spawner/inspect_left_mirror;2100:mark;200:veh_spawner/inspect_finish");
    if (scenario.size() != 5 || scenario[3].delay != 2100 || scenario[2].key != "veh_spawner/inspect_left_mirror") return 1;
    for (auto v : {"", "250:mark;", "10:mark", "180:mark;200:unknown", "180:veh_cat_a/../other", "x:mark",
                   "100000:mark", "250:vehicle/delete", "300:veh_spawner/name_spawn_and_enter/other",
                   "500:veh_cat_abc/key\n", "a0:mark", "150:mark;;250:mark", "250:veh_spawner/_spawn_and_enter"})
        if (!parse(v).empty()) return 2;
    std::string large{"150:mark"};
    for (int i=0; i<512; ++i) large += ";150:mark";
    if (!parse(large).empty()) return 3;
    return 0;
}
