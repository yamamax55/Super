#include "core/game_data.h"

namespace sm {
namespace {
template <class T>
const T* findById(const std::vector<T>& rows, const std::string& id) {
    for (const auto& r : rows) if (r.id == id) return &r;
    return nullptr;
}
}  // namespace
const ProductDef* GameData::product(const std::string& id) const { return findById(products, id); }
const CategoryDef* GameData::category(const std::string& id) const { return findById(categories, id); }
const SupplierDef* GameData::supplier(const std::string& id) const { return findById(suppliers, id); }
}  // namespace sm
