[ComponentEditorProps(category: "Andx/Core", description: "Cloth covers against reflections on windscreen, door windows and headlamps of a parked truck")]
class Andx_CoreWindowCoversComponentClass : ScriptComponentClass
{
}

//! Only the state is replicated. The covers are local entities without colliders that exist while they are fitted, those of the
//! windows in the doors hang on the bones of the doors.
class Andx_CoreWindowCoversComponent : ScriptComponent
{
	[Attribute(defvalue: "0", uiwidget: UIWidgets.CheckBox, desc: "Covers are on windows and headlamps at the start"), RplProp(onRplName: "OnFittedChanged")]
	protected bool m_bFitted;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Cover of the windscreen and caps of the headlamps", params: "et")]
	protected ResourceName m_sFront;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Cover of the window in the left door", params: "et")]
	protected ResourceName m_sLeft;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Cover of the window in the right door", params: "et")]
	protected ResourceName m_sRight;

	[Attribute("v_door_l01", UIWidgets.EditBox, desc: "Bone of the left door, its cover hangs on it")]
	protected string m_sLeftBone;

	[Attribute("v_door_r01", UIWidgets.EditBox, desc: "Bone of the right door, its cover hangs on it")]
	protected string m_sRightBone;

	protected static const int INTERVAL = 500;

	protected ref array<IEntity> m_aCovers = {};

	//------------------------------------------------------------------------------------------------
	//! \return the component of the truck that this part belongs to, null if it has none
	static Andx_CoreWindowCoversComponent Get(IEntity part)
	{
		if (!part)
			return null;

		return Andx_CoreWindowCoversComponent.Cast(part.GetRootParent().FindComponent(Andx_CoreWindowCoversComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the headlamps of this truck are under their caps
	static bool AreFitted(IEntity part)
	{
		Andx_CoreWindowCoversComponent covers = Get(part);
		return covers && covers.IsFitted();
	}

	//------------------------------------------------------------------------------------------------
	bool IsFitted()
	{
		return m_bFitted;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: fits the covers or takes them off for everybody
	void SetFitted(bool fitted)
	{
		if (!Replication.IsServer() || fitted == m_bFitted)
			return;

		m_bFitted = fitted;
		Replication.BumpMe();
		OnFittedChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFittedChanged()
	{
		if (!GetGame().InPlayMode())
			return;

		GetGame().GetCallqueue().Remove(Check);
		if (m_bFitted)
			GetGame().GetCallqueue().CallLater(Check, INTERVAL, true);

		Check();
	}

	//------------------------------------------------------------------------------------------------
	//! While they are fitted: the headlamps stay off, whoever switches them on, and the covers burn with the truck
	protected void Check()
	{
		if (m_bFitted && Replication.IsServer())
			SwitchHeadlampsOff();

		if (System.IsConsoleApp()) // nobody looks at them on a server
			return;

		bool wanted = m_bFitted && !Andx_CoreVehicle.IsWreck(GetOwner());
		if (wanted == !m_aCovers.IsEmpty())
			return;

		TakeOff();
		if (!wanted)
			return;

		Attach(m_sFront, string.Empty);
		Attach(m_sLeft, m_sLeftBone);
		Attach(m_sRight, m_sRightBone);
	}

	//------------------------------------------------------------------------------------------------
	protected void SwitchHeadlampsOff()
	{
		BaseLightManagerComponent lights = BaseLightManagerComponent.Cast(GetOwner().FindComponent(BaseLightManagerComponent));
		if (!lights)
			return;

		if (lights.GetLightsState(ELightType.HiBeam))
			lights.SetLightsState(ELightType.HiBeam, false);

		if (lights.GetLightsState(ELightType.Presence))
			lights.SetLightsState(ELightType.Presence, false);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] bone empty for the truck itself
	protected void Attach(ResourceName prefab, string bone)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return;

		IEntity owner = GetOwner();
		int pivot = -1;
		if (!bone.IsEmpty())
		{
			pivot = owner.GetAnimation().GetBoneIndex(bone);
			if (pivot == -1)
				return;
		}

		IEntity cover = GetGame().SpawnEntityPrefabLocal(resource, owner.GetWorld());
		if (!cover)
			return;

		vector place[4];
		Math3D.MatrixIdentity4(place);
		cover.SetTransform(place);
		owner.AddChild(cover, pivot, EAddChildFlags.AUTO_TRANSFORM);
		m_aCovers.Insert(cover);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeOff()
	{
		foreach (IEntity cover : m_aCovers)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(cover);
		}

		m_aCovers.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! For players who join later
	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteBool(m_bFitted);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		bool fitted;
		if (!reader.ReadBool(fitted))
			return false;

		if (fitted != m_bFitted)
		{
			m_bFitted = fitted;
			OnFittedChanged();
		}

		return true;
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
		if (m_bFitted)
			OnFittedChanged();
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Check);

		TakeOff();
		super.OnDelete(owner);
	}
}

//! At both corners of the windscreen, on foot. Taking them off also works from the seats in the cab
class Andx_CoreWindowCoversAction : ScriptedUserAction
{
	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Fits the covers, otherwise takes them off")]
	protected bool m_bFit;

	protected Andx_CoreWindowCoversComponent m_Component;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Component = Andx_CoreWindowCoversComponent.Get(pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		if (!m_Component || !character || Andx_CoreVehicle.IsWreck(GetOwner()))
			return false;

		if (m_bFit && character.IsInVehicle())
			return false;

		return m_Component.IsFitted() != m_bFit;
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
			m_Component.SetFitted(m_bFit);
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (m_bFit)
			outName = "Attach window covers";
		else
			outName = "Remove window covers";

		return true;
	}
}

//! Game Master, properties of a truck: covers on windows and headlamps
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class Andx_CoreWindowCoversEditorAttribute : SCR_BaseEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	protected Andx_CoreWindowCoversComponent Get(Managed item)
	{
		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(item);
		if (!editable || !editable.GetOwner() || Andx_CoreVehicle.IsWreck(editable.GetOwner()))
			return null;

		return Andx_CoreWindowCoversComponent.Cast(editable.GetOwner().FindComponent(Andx_CoreWindowCoversComponent));
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		Andx_CoreWindowCoversComponent covers = Get(item);
		if (!covers)
			return null;

		return SCR_BaseEditorAttributeVar.CreateBool(covers.IsFitted());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		Andx_CoreWindowCoversComponent covers = Get(item);
		if (var && covers)
			covers.SetFitted(var.GetBool());
	}
}

//! Saved games: covers on windows and headlamps
class Andx_CoreWindowCoversComponentSerializer : ScriptedComponentSerializer
{
	//------------------------------------------------------------------------------------------------
	override static typename GetTargetType()
	{
		return Andx_CoreWindowCoversComponent;
	}

	//------------------------------------------------------------------------------------------------
	override protected ESerializeResult Serialize(notnull IEntity owner, notnull GenericComponent component, notnull SaveContext context)
	{
		bool fitted = Andx_CoreWindowCoversComponent.Cast(component).IsFitted();
		context.WriteValue("version", 1);
		context.WriteValue("fitted", fitted);
		return ESerializeResult.OK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool Deserialize(notnull IEntity owner, notnull GenericComponent component, notnull LoadContext context)
	{
		int version;
		context.ReadValue("version", version);
		bool fitted;
		if (context.ReadValue("fitted", fitted))
			Andx_CoreWindowCoversComponent.Cast(component).SetFitted(fitted);

		return true;
	}
}
