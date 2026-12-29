extends RefCounted

const CLOTH = ['米白','靛蓝','松绿','茜红','山吹','藤紫','墨黑','湖蓝','栗棕','樱粉']
const FIELDS = {
	'cut':['短碎发','中分','长发','马尾','短卷发','短波波'], 'hair':['墨黑','栗棕','琥珀','银灰','亚麻','深蓝','葡萄紫'],
	'skinTone':['瓷白','暖杏','蜜桃','小麦','古铜','深棕'], 'face':['椭圆','圆脸','方脸'],
	'expression':['平静','微笑','坚定'], 'eyeColor':['深褐','茶色','青绿','海蓝','紫灰'],
	'outfit':['校服','工装','针织','和服'], 'coat':CLOTH, 'pants':CLOTH, 'accent':CLOTH,
	'extras':['无','挎包','发卡','眼镜','头带'], 'build':['纤细','适中','健壮'], 'height':['小巧','适中','高挑']
}
const LABELS = {'cut':'发型','hair':'发色','skinTone':'肤色','face':'脸型','expression':'表情','eyeColor':'瞳色','outfit':'服装','coat':'上衣','pants':'下装','accent':'点缀','extras':'配饰','build':'体型','height':'身高'}
const FABRIC = ['eee1c7','415778','497968','b54f45','d79a46','85739a','403e49','5688a0','855644','d98e86']
const PALETTE = {
	'hair':['42373b','844837','ae633c','afa9aa','d3a86f','3b485d','6c4259'],
	'skinTone':['f8dac5','f4c49d','e9ad91','d59768','b47652','824d3e'],
	'eyeColor':['493336','865332','3c7868','40698b','725571'],
	'coat':FABRIC,'pants':FABRIC,'accent':FABRIC
}
const DEFAULTS = [
	[0,0,1,0,0,0,0,0,1,1,1,0,1],
	[3,1,0,1,1,1,2,3,6,4,2,1,0],
	[4,3,3,2,0,0,1,2,8,0,3,2,2],
	[1,5,2,0,2,1,1,7,6,0,4,1,1]
]
const PATH = 'user://people.json'

static func preset(id: int) -> Dictionary:
	var result = {}
	for field in FIELDS: result[field] = DEFAULTS[id][result.size()]
	return result

static func color(look: Dictionary,field: String) -> Color:
	return Color(PALETTE[field][look[field]])

static func load_recipes(path: String, catalog) -> Array:
	var data = JSON.parse_string(FileAccess.get_file_as_string(path)) if FileAccess.file_exists(path) else null
	var result = []
	for i in catalog.DEFAULTS.size():
		var look = catalog.preset(i)
		if data is Array and i < data.size() and data[i] is Dictionary:
			for field in catalog.FIELDS:
				var value = data[i].get(field)
				if (value is float or value is int) and value >= 0 and value < catalog.FIELDS[field].size() and int(value) == value:
					look[field] = int(value)
		result.append(look)
	return result

static func save_recipes(path: String, recipes: Array) -> bool:
	var file = FileAccess.open(path,FileAccess.WRITE)
	return file != null and file.store_string(JSON.stringify(recipes))
