enum Andx_ECoreFlag
{
	None,
	Blue,
	Green
}

[ComponentEditorProps(category: "Andx/Core", description: "Convoy flag on the driver's side: blue, or green on the last vehicle")]
class Andx_CoreFlagComponentClass : ScriptComponentClass
{
}

//! Only the colour is replicated. Pole and cloth are local entities that exist while the flag is up.
class Andx_CoreFlagComponent : ScriptComponent
{
	[Attribute(defvalue: "0", uiwidget: UIWidgets.ComboBox, desc: "Flag at the start", enumType: Andx_ECoreFlag), RplProp(onRplName: "OnFlagChanged")]
	protected Andx_ECoreFlag m_eFlag;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Pole with its holder", params: "et")]
	protected ResourceName m_sPole;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Blue cloth", params: "et")]
	protected ResourceName m_sBlue;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Green cloth, last vehicle", params: "et")]
	protected ResourceName m_sGreen;

	[Attribute("0 0 0", UIWidgets.Coords, desc: "Foot of the pole on the ground, counted from the vehicle")]
	protected vector m_vPole;

	[Attribute("0 0 0", UIWidgets.Coords, desc: "Upper corner of the cloth at the pole, counted from the vehicle")]
	protected vector m_vCloth;

	[Attribute("1", UIWidgets.EditBox, desc: "Size of the cloth, 1 is two metres long")]
	protected float m_fScale;

	[Attribute("28", UIWidgets.EditBox, desc: "The cloth stays between these two directions, so that it never blows into the cab. Degrees, 0 straight back, 90 away from the vehicle to the left, 180 to the front")]
	protected float m_fFrom;

	[Attribute("152", UIWidgets.EditBox, desc: "The other end of the free side")]
	protected float m_fTo;

	protected static const int INTERVAL = 500;
	protected static const float VISIBLE = 80; // metres, further away nobody sees where the cloth points
	protected static const float CALM = 1; // m/s, less does not turn the cloth
	protected static const float TURN = 90; // degrees per second

	protected IEntity m_Pole;
	protected IEntity m_Cloth;
	protected ref array<int> m_aBones = {};
	protected float m_fDirection;
	protected vector m_vLast;
	protected vector m_vSpeed;
	protected float m_fTime;

	//------------------------------------------------------------------------------------------------
	Andx_ECoreFlag GetFlag()
	{
		return m_eFlag;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: changes the flag for everybody
	void SetFlag(Andx_ECoreFlag flag)
	{
		if (flag == m_eFlag)
			return;

		m_eFlag = flag;
		Replication.BumpMe();
		OnFlagChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFlagChanged()
	{
		if (System.IsConsoleApp()) // nobody looks at it on a server
			return;

		TakeDown();
		GetGame().GetCallqueue().Remove(Check);
		if (m_eFlag == Andx_ECoreFlag.None)
			return;

		GetGame().GetCallqueue().CallLater(Check, INTERVAL, true);
		Check();
	}

	//------------------------------------------------------------------------------------------------
	//! The flag burns with the vehicle and returns when it is repaired
	protected void Check()
	{
		bool wanted = !Andx_CoreVehicle.IsWreck(GetOwner());
		if (wanted == (m_Cloth != null))
			return;

		if (wanted)
			PutUp();
		else
			TakeDown();
	}

	//------------------------------------------------------------------------------------------------
	//! The game's cloth trails backwards and swings by up to 85 degrees to both sides, whatever the wind does: half of the time it would be in the cab.
	//! It is turned about the pole: into the wind of the world and the drive together, on the free side only, with a part of its swing
	protected void Guide()
	{
		if (!m_Cloth || !m_Cloth.GetAnimation() || m_aBones.IsEmpty())
			return;

		IEntity owner = GetOwner();
		BaseWorld world = owner.GetWorld();
		float now = world.GetWorldTime() * 0.001;
		float step = now - m_fTime;
		if (step <= 0)
			return;

		vector origin = owner.GetOrigin();
		if (step < 0.5)
			m_vSpeed = vector.Lerp(m_vSpeed, (origin - m_vLast) * (1 / step), Math.Min(step * 4, 1));
		m_vLast = origin;
		m_fTime = now;

		vector camera[4];
		world.GetCurrentCamera(camera);
		if (vector.DistanceSq(camera[3], origin) > VISIBLE * VISIBLE)
			return;

		float wanted = GetWanted();
		m_fDirection += Math.Clamp(wanted - m_fDirection, -TURN * step, TURN * step);

		// where the animation points just now
		vector sum;
		foreach (int bone : m_aBones)
		{
			vector place[4];
			m_Cloth.GetAnimation().GetBoneMatrix(bone, place);
			sum += place[3];
		}

		float swing = Math.Atan2(-sum[0], -sum[2]) * Math.RAD2DEG;
		float part = Math.Lerp(0.2, 0.08, Math.Clamp(m_vSpeed.Length() / 10, 0, 1)); // the faster, the steadier
		m_Cloth.SetYawPitchRoll(Vector(m_fDirection + swing * part - swing, 0, 0));
		m_Cloth.Update();
	}

	//------------------------------------------------------------------------------------------------
	//! Direction the air wants to blow the cloth to, held within the free side
	protected float GetWanted()
	{
		vector air = -m_vSpeed;
		ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (world && world.GetTimeAndWeatherManager())
		{
			TimeAndWeatherManagerEntity weather = world.GetTimeAndWeatherManager();
			air += Vector(weather.GetWindDirection() + 180, 0, 0).AnglesToVector() * weather.GetWindSpeed(); // the wind comes from its direction
		}

		air = GetOwner().VectorToLocal(air);
		air[1] = 0;
		if (air.Length() < CALM)
			return m_fDirection;

		float direction = Math.Atan2(-air[0], -air[2]) * Math.RAD2DEG;
		if (direction >= m_fFrom && direction <= m_fTo)
			return direction;

		// towards the vehicle: the closer end, and there it stays while the wind only wavers
		float middle = (m_fFrom + m_fTo) * 0.5;
		float off = direction - middle;
		if (off > 180)
			off -= 360;
		else if (off < -180)
			off += 360;

		if (Math.AbsFloat(off) > 165)
			off = m_fDirection - middle;

		if (off > 0)
			return m_fTo;

		return m_fFrom;
	}

	//------------------------------------------------------------------------------------------------
	protected void PutUp()
	{
		TakeDown();
		ResourceName cloth = m_sBlue;
		if (m_eFlag == Andx_ECoreFlag.Green)
			cloth = m_sGreen;

		m_Pole = Attach(m_sPole, m_vPole, 1);
		m_Cloth = Attach(cloth, m_vCloth, m_fScale);
		if (!m_Cloth || !m_Cloth.GetAnimation())
			return;

		array<string> names = {};
		m_Cloth.GetAnimation().GetBoneNames(names);
		m_aBones.Clear();
		foreach (string name : names)
		{
			if (name.Contains("jiggle"))
				m_aBones.Insert(m_Cloth.GetAnimation().GetBoneIndex(name));
		}

		m_vSpeed = vector.Zero;
		m_vLast = GetOwner().GetOrigin();
		m_fTime = 0;
		m_fDirection = m_fFrom;
		m_fDirection = GetWanted();
		GetGame().GetCallqueue().CallLater(Guide, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity Attach(ResourceName prefab, vector position, float scale)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;

		IEntity owner = GetOwner();
		IEntity entity = GetGame().SpawnEntityPrefabLocal(resource, owner.GetWorld());
		if (!entity)
			return null;

		vector place[4];
		Math3D.MatrixIdentity4(place);
		place[3] = position;
		entity.SetTransform(place);
		entity.SetScale(scale);
		owner.AddChild(entity, -1, EAddChildFlags.AUTO_TRANSFORM);
		return entity;
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeDown()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Guide);

		SCR_EntityHelper.DeleteEntityAndChildren(m_Cloth);
		SCR_EntityHelper.DeleteEntityAndChildren(m_Pole);
		m_Cloth = null;
		m_Pole = null;
	}

	//------------------------------------------------------------------------------------------------
	//! For players who join later
	override bool RplSave(ScriptBitWriter writer)
	{
		writer.WriteInt(m_eFlag);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		int flag;
		if (!reader.ReadInt(flag))
			return false;

		if (flag != m_eFlag)
		{
			m_eFlag = flag;
			OnFlagChanged();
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
		if (GetGame().InPlayMode() && m_eFlag != Andx_ECoreFlag.None)
			OnFlagChanged();
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Check);

		TakeDown();
		super.OnDelete(owner);
	}
}

//! At the left end of the bumper, on foot: one action for each flag that is not up
class Andx_CoreFlagAction : ScriptedUserAction
{
	[Attribute(defvalue: "0", uiwidget: UIWidgets.ComboBox, desc: "Flag after the action", enumType: Andx_ECoreFlag)]
	protected Andx_ECoreFlag m_eFlag;

	protected Andx_CoreFlagComponent m_Component;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Component = Andx_CoreFlagComponent.Cast(pOwnerEntity.FindComponent(Andx_CoreFlagComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		if (!m_Component || !character || character.IsInVehicle() || Andx_CoreVehicle.IsWreck(GetOwner()))
			return false;

		return m_Component.GetFlag() != m_eFlag;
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
			m_Component.SetFlag(m_eFlag);
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (m_eFlag == Andx_ECoreFlag.Blue)
			outName = "Put up blue flag (convoy)";
		else if (m_eFlag == Andx_ECoreFlag.Green)
			outName = "Put up green flag (last vehicle)";
		else
			outName = "Take convoy flag down";

		return true;
	}
}

//! Saved games: convoy flag
class Andx_CoreFlagComponentSerializer : ScriptedComponentSerializer
{
	//------------------------------------------------------------------------------------------------
	override static typename GetTargetType()
	{
		return Andx_CoreFlagComponent;
	}

	//------------------------------------------------------------------------------------------------
	override protected ESerializeResult Serialize(notnull IEntity owner, notnull GenericComponent component, notnull SaveContext context)
	{
		int flag = Andx_CoreFlagComponent.Cast(component).GetFlag();
		context.WriteValue("version", 1);
		context.WriteValue("flag", flag);
		return ESerializeResult.OK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool Deserialize(notnull IEntity owner, notnull GenericComponent component, notnull LoadContext context)
	{
		int version;
		context.ReadValue("version", version);
		int flag;
		if (context.ReadValue("flag", flag))
			Andx_CoreFlagComponent.Cast(component).SetFlag(flag);

		return true;
	}
}
