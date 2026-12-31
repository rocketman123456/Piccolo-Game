extends Resource

## Clue titles are persistent save ids. Edit their descriptions, not the keys.
@export var details: Dictionary[String,String] = {}
@export var memories: Dictionary[String,String] = {}
@export var letter: String
@export var revisits: Dictionary[String,PackedStringArray] = {}
@export var answers: Dictionary[String,PackedStringArray] = {}

@export_group("Objectives")
@export_multiline var inspect_again: String
@export_multiline var confirm: String
@export_multiline var completed: String
@export_multiline var revisit: String
@export_multiline var investigate: String
@export_multiline var find_resident: String
@export_multiline var key_decision: String
@export_multiline var ask_decision: String

@export_group("Dialogue")
@export_multiline var question: String
@export_multiline var phone: String
@export_multiline var fragment: String
@export_multiline var clarification: String
@export_multiline var discovery: String
@export_multiline var poster: String
@export_multiline var meeting: String
@export_multiline var found: String
@export_multiline var report: String
@export_multiline var lamp: String
@export_multiline var runner: String
@export_multiline var search: String
