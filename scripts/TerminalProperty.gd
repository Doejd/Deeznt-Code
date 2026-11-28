extends HSlider
@onready var terminal = $"../../../../../../Editor_Container/VSplitContainer".find_child("*Host")
@onready var control = $"../../../../../.."
@export var modifies_property : String = ""

func _ready() -> void:
	control.connect("emit_setting", _on_emit_setting)

func _on_restart_terminal_set_new_terminal_properties() -> void:
	if terminal.get(modifies_property) == null: return
	terminal.set(modifies_property, value)
	control.SettingManager.terminal_map[modifies_property] = value

func _on_emit_setting(_should_load_last_project : Variant) -> void:
	var property = terminal.get(modifies_property)
	if property == null: return
	if control.SettingManager.terminal_map.has(modifies_property): 
		value = control.SettingManager.terminal_map[modifies_property]
	terminal.set(modifies_property, value)
