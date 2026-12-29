extends Resource

@export var inscription: String
@export_group("Approach")
@export_enum("松木","榻榻米","青石") var gate_paving: int
@export_enum("石灯笼","朱提灯") var lantern: int
@export_enum("松木","榻榻米","青石") var walkway: int
@export_group("Hall")
@export_enum("松木","榻榻米","青石") var central_floor: int
@export_enum("松木","榻榻米","青石") var wing_floor: int
@export_enum("木格","茶绿暖帘","绛红暖帘","靛青暖帘","琥珀暖帘") var entrance: int
@export_enum("木格","茶绿暖帘","绛红暖帘","靛青暖帘","琥珀暖帘") var passage: int
@export_group("Initial editable layout")
@export_enum("米白","深木","白灰","拼板木墙","砌石墙","朱漆格墙") var wall: int
@export_enum("米白","深木","白灰","拼板木墙","砌石墙","朱漆格墙") var partition: int
@export_enum("透空","灯纸","烟蓝玻璃") var window: int
@export_enum("青瓦","赤瓦","墨瓦","神社歇山顶") var roof: int
@export var cabinets: Array[Vector2i] = []
@export var benches: Array[Vector2i] = []
@export var altar_cell: Vector2i
