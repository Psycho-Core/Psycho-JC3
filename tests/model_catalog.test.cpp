#include "../src/game/model_catalog.h"

#include <cassert>
#include <string>
#include <thread>
#include <vector>

int main() {
    mc::ModelCatalog catalog;
    assert(catalog.Count() == 0);
    assert(catalog.Generation() == 0);

    assert(catalog.Add("glowstick_yellow"));
    const auto afterFirstInsert = catalog.Generation();
    assert(afterFirstInsert == 1);
    assert(catalog.Count() == 1);

    // Repeated resource lookups must not grow the set or cause needless cache churn.
    assert(!catalog.Add("glowstick_yellow"));
    assert(catalog.Generation() == afterFirstInsert);
    assert(catalog.Count() == 1);

    assert(catalog.Add("vehicle_sportcar"));
    assert(catalog.Add("xxl_vehicle_bavarium"));
    assert(catalog.Add("xxl_weapon_rifle"));
    assert(catalog.Add("xxl_weapon_shotgun"));
    assert(catalog.Add("xxl_weapon_pistol"));
    assert(catalog.Add("xxl_weapon_rocket"));
    assert(catalog.Add("xxl_weapon_smg"));
    assert(catalog.Add("xxl_weapon_grenade"));
    assert(catalog.Generation() == afterFirstInsert + 8);
    const std::vector<std::string> expected = {
        "glowstick_yellow", "vehicle_sportcar", "xxl_vehicle_bavarium", "xxl_weapon_grenade",
        "xxl_weapon_pistol", "xxl_weapon_rifle", "xxl_weapon_rocket", "xxl_weapon_shotgun", "xxl_weapon_smg"};
    assert(catalog.Snapshot() == expected);
    const auto xxlMatches = catalog.Search("XXL_");
    assert(xxlMatches.size() == 7);
    assert(catalog.Search("VEHICLE").size() == 2);
    assert(catalog.Search("missing").empty());
    assert(mc::ModelNameMatchesCategory("xxl_vehicle_bavarium", mc::ModelCategory::Vehicles));
    assert(mc::ModelNameMatchesCategory("xxl_weapon_rifle", mc::ModelCategory::Weapons));
    assert(mc::ModelNameMatchesCategory("custom_unknown_asset", mc::ModelCategory::All));
    assert(!mc::ModelNameMatchesCategory("custom_unknown_asset", mc::ModelCategory::Weapons));

    // Search returns the full filtered set; the UI, not the catalog, paginates results.
    for (int item = 0; item < 8; ++item) catalog.Add("xxl_catalog_item_" + std::to_string(item));
    assert(catalog.Search("xxl_").size() == 15);
    const auto firstPage = mc::GetModelCatalogPage(15, 0, 4);
    const auto middlePage = mc::GetModelCatalogPage(15, 1, 4);
    const auto lastPage = mc::GetModelCatalogPage(15, 3, 4);
    const auto clampedPage = mc::GetModelCatalogPage(15, 99, 4);
    assert(firstPage.offset == 0 && firstPage.count == 4 && firstPage.pageCount == 4);
    assert(middlePage.offset == 4 && middlePage.count == 4);
    assert(lastPage.index == 3 && lastPage.offset == 12 && lastPage.count == 3);
    assert(clampedPage.index == 3 && clampedPage.offset == 12 && clampedPage.count == 3);
    const auto emptyPage = mc::GetModelCatalogPage(0, 0, 4);
    assert(emptyPage.pageCount == 1 && emptyPage.count == 0);

    // Explicit refresh invalidates filtered UI choices without changing catalog contents.
    const auto beforeRefresh = catalog.Generation();
    catalog.Invalidate();
    assert(catalog.Generation() == beforeRefresh + 1);
    assert(catalog.Count() == expected.size() + 8);
    assert(catalog.Snapshot().size() == expected.size() + 8);

    // The resource hook may be called from multiple game threads.
    std::vector<std::thread> workers;
    for (int worker = 0; worker < 4; ++worker) {
        workers.emplace_back([&catalog, worker] {
            for (int item = 0; item < 100; ++item) {
                catalog.Add("resource_" + std::to_string(worker) + "_" + std::to_string(item));
            }
        });
    }
    for (auto& worker : workers) worker.join();
    assert(catalog.Count() == expected.size() + 8 + 400);
    assert(catalog.Generation() == beforeRefresh + 1 + 400);
}
