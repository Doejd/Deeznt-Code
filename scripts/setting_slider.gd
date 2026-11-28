extends HSlider
@export var modifies_property : String = ""
@onready var editor = $"../../../../../../Editor_Container".find_child("Editor")
@onready var control = $"../../../../../.."
@onready var terminal = $"../../../../../../Editor_Container/VSplitContainer".find_child("*Host")

func _on_drag_ended(_value_changed: bool) -> void:
	if not _value_changed: return
	if modifies_property == "font_size": 
		control.font_size = value
		control.update_font_size()
		control.SettingManager.preference_setting_map.font_size = value
	else:
		var property = editor.get(modifies_property)
		if property != null:
			editor.set(modifies_property, value)
		control.SettingManager.preference_setting_map[modifies_property] = value

func _on_control_emit_setting(_should_load_last_project: Variant) -> void:
	if modifies_property == "font_size":
		var property = editor.get_theme_font_size("font_size")
		if property == null: return
		set("value", property)
	elif modifies_property == "indent_size":
		var property = editor.get_tab_size()
		if property == null: return
		set("value", property)
