extends Resource

## Stable lot number used by interiors, shopkeepers and map markers.
@export_range(0,19) var id: int
@export var title: String
@export_range(1,3) var floors := 2
@export_enum("米白","深木","白灰","拼板木墙","砌石墙","朱漆格墙") var plaster: int
@export_enum("木格","茶绿暖帘","绛红暖帘","靛青暖帘","琥珀暖帘") var door: int
@export_enum("透空","灯纸","烟蓝玻璃") var window: int
@export var full_height_window: bool
@export_enum("自动:-1","松木:0","榻榻米:1","青石:2") var ground := -1
@export_enum("青瓦","赤瓦","墨瓦") var roof: int
@export var service_roof: bool
@export var fluorescent: bool
