enum Andx_ECoreEchelon
{
	None,
	Squad,
	Section,
	Platoon,
	Company,
	Battalion,
	Regiment
}

[ComponentEditorProps(category: "Andx/Core", description: "Number plate with tape and tactical sign. Base for the component of each vehicle mod")]
class Andx_CoreMarkingsComponentClass : ScriptComponentClass
{
}

//! Every character is its own small surface on the vehicle; this component gives each one the matching material.
//! A mod derives its own component from it, with its symbols (GetSymbol) and its list of materials (GetMaterial).
class Andx_CoreMarkingsComponent : ScriptComponent
{
	[Attribute(defvalue: "123456", uiwidget: UIWidgets.EditBox, desc: "Six digits after 'Y-', spaces are ignored", category: "Number plate")]
	protected string m_sPlateNumber;

	[Attribute(defvalue: "0", uiwidget: UIWidgets.CheckBox, desc: "Both plates are covered with olive tape", category: "Number plate"), RplProp(onRplName: "OnMarkingsChanged")]
	protected bool m_bPlateTaped;

	[Attribute(defvalue: "", uiwidget: UIWidgets.ResourceNamePicker, desc: "Material of a plate covered with tape", params: "emat", category: "Number plate")]
	protected ResourceName m_sTape;

	[Attribute(defvalue: "4", uiwidget: UIWidgets.ComboBox, desc: "Unit size, shown above the frame", enumType: Andx_ECoreEchelon, category: "Tactical sign")]
	protected Andx_ECoreEchelon m_eEchelon;

	[Attribute(defvalue: "", uiwidget: UIWidgets.EditBox, desc: "Left of the frame, for example the company. Up to 2 characters, A-Z and 0-9", category: "Tactical sign")]
	protected string m_sLeft;

	[Attribute(defvalue: "", uiwidget: UIWidgets.EditBox, desc: "Right of the frame, for example platoon or battalion. Up to 3 characters, A-Z and 0-9", category: "Tactical sign")]
	protected string m_sRight;

	[Attribute(defvalue: "0", uiwidget: UIWidgets.CheckBox, desc: "Black instead of white, for light paint", category: "Tactical sign")]
	protected bool m_bDarkSign;

	//------------------------------------------------------------------------------------------------
	//! For the mod: name of the symbol in the frame
	protected string GetSymbol()
	{
		return "None";
	}

	//------------------------------------------------------------------------------------------------
	//! For the mod: material of a character, symbol or unit size
	//! \param[in] key such as Sign_A, Sign_Blank, Plate_7, Symbol_Recon, Echelon_Company, with _Dark for black
	//! \return empty if there is none
	protected ResourceName GetMaterial(string key)
	{
		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! For the mod: what it exchanges in addition, made with Remap() or RemapTo()
	protected string GetMore(notnull array<string> slots)
	{
		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! For the mod: the vehicle and what else carries markings
	protected void ApplyAll(notnull IEntity owner)
	{
		Apply(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Digits of the plate are black, the sign is white or black
	protected string Remap(notnull array<string> slots, string slot, string key)
	{
		ResourceName material;
		if (m_bDarkSign)
			material = GetMaterial(key + "_Dark");
		if (material.IsEmpty())
			material = GetMaterial(key);
		if (material.IsEmpty())
			material = GetMaterial("Sign_Blank");

		return RemapTo(slots, slot, material);
	}

	//------------------------------------------------------------------------------------------------
	//! \return empty if the model does not have this material or there is nothing to put there
	protected string RemapTo(notnull array<string> slots, string slot, ResourceName material)
	{
		if (material.IsEmpty() || !slots.Contains(slot))
			return string.Empty;

		return string.Format("$remap '%1' '%2';", slot, material);
	}

	//------------------------------------------------------------------------------------------------
	protected string Character(string text, int index, string prefix)
	{
		if (index < 0 || index >= text.Length())
			return prefix + "Blank";

		return prefix + text.Substring(index, 1);
	}

	//------------------------------------------------------------------------------------------------
	protected string Clean(string text)
	{
		text.Replace(" ", "");
		text.ToUpper();
		return text;
	}

	//------------------------------------------------------------------------------------------------
	bool IsPlateTaped()
	{
		return m_bPlateTaped;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: cover both plates with tape, or remove it, for everybody
	void SetPlateTaped(bool taped)
	{
		if (taped == m_bPlateTaped)
			return;

		m_bPlateTaped = taped;
		Replication.BumpMe();
		OnMarkingsChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMarkingsChanged()
	{
		ApplyAll(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	//! For players who join later. A mod with more to tell writes it after this, in the same order as in RplLoad
	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteBool(m_bPlateTaped);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		bool taped;
		if (!reader.ReadBool(taped))
			return false;

		if (taped != m_bPlateTaped)
		{
			m_bPlateTaped = taped;
			OnMarkingsChanged();
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] owner the vehicle or a part of it
	void Apply(notnull IEntity owner)
	{
		VObject mesh = owner.GetVObject();
		if (!mesh)
			return;

		string materials[256];
		array<string> slots = {};
		for (int i = 0, count = mesh.GetMaterials(materials); i < count; i++)
		{
			slots.Insert(materials[i]);
		}

		string plate;
		if (!m_bPlateTaped)
			plate = Clean(m_sPlateNumber);

		string left = Clean(m_sLeft);
		string right = Clean(m_sRight);

		string remap = Remap(slots, "Sign_Symbol", "Symbol_" + GetSymbol());
		remap += Remap(slots, "Sign_Echelon", "Echelon_" + typename.EnumToString(Andx_ECoreEchelon, m_eEchelon));

		// right-aligned, so that a single character stands next to the frame
		remap += Remap(slots, "Sign_Left1", Character(left, left.Length() - 2, "Sign_"));
		remap += Remap(slots, "Sign_Left2", Character(left, left.Length() - 1, "Sign_"));

		for (int i = 0; i < 3; i++)
		{
			remap += Remap(slots, "Sign_Right" + (i + 1).ToString(), Character(right, i, "Sign_"));
		}

		for (int i = 0; i < 6; i++)
		{
			remap += Remap(slots, "Plate_Digit" + (i + 1).ToString(), Character(plate, i, "Plate_"));
		}

		if (m_bPlateTaped)
			remap += RemapTo(slots, "Number_Plate", m_sTape);

		remap += GetMore(slots);

		if (!remap.IsEmpty()) // steps and wrecks have none
			owner.SetObject(mesh, remap);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		ApplyAll(owner);
	}

#ifdef WORKBENCH
	//------------------------------------------------------------------------------------------------
	override void _WB_OnInit(IEntity owner, inout vector mat[4], IEntitySource src)
	{
		ApplyAll(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Shows a changed value at once in the World Editor
	override bool _WB_OnKeyChanged(IEntity owner, BaseContainer src, string key, BaseContainerList ownerContainers, IEntity parent)
	{
		ApplyAll(owner);
		return false;
	}
#endif
}

//! At both number plates, from outside: cover both with tape, or remove it from both.
class Andx_CorePlateTapeAction : ScriptedUserAction
{
	[Attribute(defvalue: "1", desc: "True covers, false removes")]
	protected bool m_bTape;

	protected Andx_CoreMarkingsComponent m_Markings;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Markings = Andx_CoreMarkingsComponent.Cast(pOwnerEntity.FindComponent(Andx_CoreMarkingsComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		if (!m_Markings || !character || character.IsInVehicle() || Andx_CoreVehicle.IsWreck(GetOwner()))
			return false;

		return m_Markings.IsPlateTaped() != m_bTape;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (Andx_CoreVehicle.IsStanding(GetOwner()))
			return true;

		SetCannotPerformReason("The vehicle must stand still");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Checks again: two players may have started at the same time
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (Replication.IsServer() && CanBeShownScript(pUserEntity) && CanBePerformedScript(pUserEntity))
			m_Markings.SetPlateTaped(m_bTape);
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (m_bTape)
			outName = "Tape over number plate";
		else
			outName = "Remove tape";

		return true;
	}
}

//! Game Master, properties of a vehicle: tape over the number plates
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class Andx_CorePlateTapeEditorAttribute : SCR_BaseEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	protected Andx_CoreMarkingsComponent Get(Managed item)
	{
		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(item);
		if (!editable || !editable.GetOwner() || Andx_CoreVehicle.IsWreck(editable.GetOwner()))
			return null;

		return Andx_CoreMarkingsComponent.Cast(editable.GetOwner().FindComponent(Andx_CoreMarkingsComponent));
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		Andx_CoreMarkingsComponent markings = Get(item);
		if (!markings)
			return null;

		return SCR_BaseEditorAttributeVar.CreateBool(markings.IsPlateTaped());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		Andx_CoreMarkingsComponent markings = Get(item);
		if (var && markings)
			markings.SetPlateTaped(var.GetBool());
	}
}

//! Saved games: tape on the number plates. A mod derives its own from it and names its component in GetTargetType
class Andx_CoreMarkingsComponentSerializer : ScriptedComponentSerializer
{
	//------------------------------------------------------------------------------------------------
	override static typename GetTargetType()
	{
		return Andx_CoreMarkingsComponent;
	}

	//------------------------------------------------------------------------------------------------
	override protected ESerializeResult Serialize(notnull IEntity owner, notnull GenericComponent component, notnull SaveContext context)
	{
		bool taped = Andx_CoreMarkingsComponent.Cast(component).IsPlateTaped();
		context.WriteValue("version", 1);
		context.WriteValue("plateTaped", taped);
		return ESerializeResult.OK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool Deserialize(notnull IEntity owner, notnull GenericComponent component, notnull LoadContext context)
	{
		int version;
		context.ReadValue("version", version);
		bool taped;
		if (context.ReadValue("plateTaped", taped))
			Andx_CoreMarkingsComponent.Cast(component).SetPlateTaped(taped);

		return true;
	}
}
