extends Resource

## Append-only save identifier, independent of catalog order.
@export var id: int
@export var label: String
@export_enum('工具:1','种子:2','建材:3','作物:4','食品:5','农资:6','服饰:7') var category: int = 6
@export_range(1,999) var stack_limit: int = 99
@export_range(0,99999) var sale_price: int
