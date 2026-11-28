"""Build assets/products.json from assets-src/products.csv (docs/detail-save-data.md section 2.1).

Python 3, standard library only. The game's build does not include this. Run from anywhere:

    python3 tools/import_products.py

Exit 0: the file is written. Exit 1: a problem in the CSV; every problem is listed and the file is left as it was.
"""
import csv
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "assets-src" / "products.csv"
TARGET = ROOT / "assets" / "products.json"

# The columns of the CSV that the JSON uses ("note" is left out).
COLUMNS = ("id", "jan", "name", "maker", "size", "category", "category_label", "base_price", "cost_rate",
           "shelf_life_days", "supplier")
# The utility of choosing nothing ("u0"), the same in every category.
U0 = 0.5
# A buyer of these categories takes FRESH_UNITS on average; a buyer of any other category takes OTHER_UNITS.
FRESH_CATEGORIES = ("meat", "fish", "vegetable")
FRESH_UNITS = 1.3
OTHER_UNITS = 1.0
BASE_UTILITY = 0.0
# The suppliers and what the CSV names in its "supplier" column.
SUPPLIERS = (
    {"id": "s01", "label": "生鮮", "leadDays": 1, "minQty": 1},
    {"id": "s02", "label": "日配", "leadDays": 1, "minQty": 6},
    {"id": "s03", "label": "加工食品", "leadDays": 2, "minQty": 12},
    {"id": "s04", "label": "日用品", "leadDays": 3, "minQty": 6},
    {"id": "inhouse", "label": "自店", "leadDays": 0, "minQty": 1},
)


class SourceProblem(Exception):
    """The CSV cannot be turned into a valid products.json. The message lists every problem."""


def number(text, kind, what, line, problems):
    """int or float from the cell, or None after adding a problem."""
    try:
        return kind(text)
    except ValueError:
        problems.append(f"line {line}: {what} is not a number: {text!r}")
        return None


def read_source(path):
    """(categories, products) as the JSON rows: categories in the order of first appearance, products in the CSV order."""
    supplier_ids = {supplier["id"] for supplier in SUPPLIERS}
    labels = {}       # category id -> label
    products = []
    ids = set()
    problems = []
    with path.open(encoding="utf-8-sig", newline="") as source:   # utf-8-sig: a BOM at the start of the CSV is not part of "id"
        reader = csv.DictReader(source)
        missing = [name for name in COLUMNS if name not in (reader.fieldnames or [])]
        if missing:
            raise SourceProblem(f"{path.name}: columns missing: {', '.join(missing)}")
        for row in reader:
            line = reader.line_num
            cell = {name: (row.get(name) or "").strip() for name in COLUMNS}
            if not any(cell.values()):
                continue   # an empty line
            bad = len(problems)

            def reject(message):
                problems.append(f"line {line}: {message}")

            product_id, category = cell["id"], cell["category"]
            if not product_id:
                reject("id is empty")
            elif product_id in ids:
                reject(f'duplicate id "{product_id}"')
            if not cell["name"]:
                reject("name is empty")
            if not category:
                reject("category is empty")
            elif category in labels and labels[category] != cell["category_label"]:
                reject(f'category "{category}" has two labels: "{labels[category]}" and "{cell["category_label"]}"')
            if cell["supplier"] not in supplier_ids:
                reject(f'unknown supplier "{cell["supplier"]}"')
            base_price = number(cell["base_price"], int, "base_price", line, problems)
            cost_rate = number(cell["cost_rate"], float, "cost_rate", line, problems)
            shelf_life_days = number(cell["shelf_life_days"], int, "shelf_life_days", line, problems)
            if base_price is not None and base_price <= 0:
                reject(f"base_price must be above 0: {base_price}")
            if cost_rate is not None and not 0.0 <= cost_rate <= 1.0:
                reject(f"cost_rate must be within 0..1: {cost_rate}")
            if shelf_life_days is not None and shelf_life_days < 0:
                reject(f"shelf_life_days must be 0 or more: {shelf_life_days}")
            if len(problems) != bad:
                continue

            ids.add(product_id)
            labels.setdefault(category, cell["category_label"])
            products.append({
                "id": product_id,
                "jan": cell["jan"],
                "name": cell["name"],
                "maker": cell["maker"],
                "size": cell["size"],
                "category": category,
                "basePrice": base_price,
                "costRate": cost_rate,
                "shelfLifeDays": shelf_life_days,
                "supplier": cell["supplier"],
                "unitsPerBuyer": FRESH_UNITS if category in FRESH_CATEGORIES else OTHER_UNITS,
                "baseUtility": BASE_UTILITY,
            })
    if problems:
        raise SourceProblem("\n".join(problems))
    categories = [{"id": category_id, "label": label, "u0": U0} for category_id, label in labels.items()]
    return categories, products


def json_text(categories, products):
    """The file: one row per line, so that a change in one product is one line of diff."""
    def block(name, rows):
        lines = ",\n".join("    " + json.dumps(row, ensure_ascii=False) for row in rows)
        return f'  "{name}": [\n{lines}\n  ]'

    blocks = ",\n".join([block("categories", categories), block("suppliers", SUPPLIERS), block("products", products)])
    return "{\n" + blocks + "\n}\n"


def main():
    try:
        categories, products = read_source(SOURCE)
    except (SourceProblem, OSError, UnicodeError) as problem:
        print(f"import_products: {problem}", file=sys.stderr)
        return 1
    TARGET.parent.mkdir(parents=True, exist_ok=True)
    with TARGET.open("w", encoding="utf-8", newline="\n") as target:
        target.write(json_text(categories, products))
    print(f"import_products: wrote {TARGET.relative_to(ROOT).as_posix()}: {len(products)} products, "
          f"{len(categories)} categories, {len(SUPPLIERS)} suppliers")
    return 0


if __name__ == "__main__":
    sys.exit(main())
