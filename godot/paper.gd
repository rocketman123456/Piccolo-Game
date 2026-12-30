extends RefCounted

const INK = Color('49372f')
const SHEET = Color('fff3d9')
const TAN = Color('ebd4ac')
const RUST = Color('a44732')
const PINE = Color('334f46')
const SAGE = Color('b7c6a3')
const BLUE = Color('718da0')
const GOLD = Color('f4ca79')
const RULE = Color('b79570')
const THEME = preload('res://ui/paper.tres')

static func lettering() -> SystemFont:
	return THEME.default_font

static func box(fill: Color,edge: Color,radius=6,weight=1,shadow=0) -> StyleBoxFlat:
	var tile = StyleBoxFlat.new()
	tile.bg_color = fill
	tile.border_color = edge
	tile.set_corner_radius_all(radius)
	tile.set_border_width_all(weight)
	tile.shadow_size = shadow
	tile.shadow_color = Color('38291d4d')
	tile.shadow_offset = Vector2(1,2)
	return tile

# Shared insets keep each line aligned when keyboard focus or hover moves.
static func entry(fill: Color,accent: Color) -> StyleBoxFlat:
	var tile = box(fill,accent,4,0)
	tile.border_width_bottom = 1
	tile.border_width_left = 4
	tile.content_margin_left = 16
	tile.content_margin_right = 16
	return tile

static func theme() -> Theme:
	return THEME

static func stamp(view: Control,at: Vector2,glyph: String):
	view.draw_rect(Rect2(at,Vector2(38,38)),RUST)
	view.draw_rect(Rect2(at+Vector2(3,3),Vector2(32,32)),SHEET,false,1)
	view.draw_string(lettering(),at+Vector2(0,27),glyph,HORIZONTAL_ALIGNMENT_CENTER,38,22,SHEET)

# Stitched binding, ruled inset and a folded bookmark on the outer edge.
static func page(view: Control,rect: Rect2):
	view.draw_rect(Rect2(Vector2.ZERO,view.size),Color('182831ad'))
	view.draw_style_box(THEME.get_stylebox('cover','Notebook'),rect.grow(7))
	view.draw_style_box(THEME.get_stylebox('edge','Notebook'),Rect2(rect.position+Vector2(2,3),rect.size))
	view.draw_style_box(THEME.get_stylebox('sheet','Notebook'),rect)
	var inner = rect.grow(-10)
	view.draw_rect(inner,Color('ceb28d'),false,1)
	var at = inner.position+Vector2(19,16)
	view.draw_dashed_line(at,at+Vector2(0,inner.size.y-32),RULE,1,4)
	for i in 6:
		var p = at+Vector2(0,20+i*(inner.size.y-72)/5)
		view.draw_circle(p,4,INK)
		view.draw_line(p-Vector2(29,1),p,TAN,3,true)
	var tab = Vector2(rect.end.x-56,rect.position.y-6)
	view.draw_colored_polygon(PackedVector2Array([tab,tab+Vector2(26,0),tab+Vector2(26,44),tab+Vector2(13,35),tab+Vector2(0,44)]),RUST)
	view.draw_line(tab+Vector2(5,7),tab+Vector2(21,7),GOLD,2)
	view.draw_line(tab+Vector2(5,12),tab+Vector2(21,12),GOLD,1)
