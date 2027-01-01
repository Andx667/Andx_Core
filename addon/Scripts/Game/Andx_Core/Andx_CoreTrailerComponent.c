[ComponentEditorProps(category: "Andx/Core", description: "Trailer that can be hitched to a truck with a coupling")]
class Andx_CoreTrailerComponentClass : ScriptComponentClass
{
}

//! Trailer. The server decides what it is coupled to and gives it to the machine that simulates the truck; there a joint holds both together.
class Andx_CoreTrailerComponent : ScriptComponent
{
	[Attribute(defvalue: "0 1 3", uiwidget: UIWidgets.Coords, desc: "Middle of the eye of the drawbar, or of the kingpin")]
	protected vector m_vEye;

	[Attribute(defvalue: "1", uiwidget: UIWidgets.ComboBox, desc: "Coupling the truck must have", enums: ParamEnumArray.FromEnum(Andx_CoreHitchType))]
	protected Andx_CoreHitchType m_eType;

	[Attribute(defvalue: "50", uiwidget: UIWidgets.EditBox, desc: "Degrees between truck and trailer before their corners would touch")]
	protected float m_fMaxAngle;

	[Attribute(defvalue: "3", desc: "How far the eye may be from the coupling, in metres: the crew pulls the trailer over by hand")]
	protected float m_fReach;

	[Attribute(defvalue: "2", desc: "First of the small wheels below the drawbar, which stand for the support wheel. They slide, so that they never steer or brake")]
	protected int m_iSupportWheel;

	[Attribute(defvalue: "", uiwidget: UIWidgets.EditBox, desc: "Animation signal of the support wheel: 1 while the trailer stands alone. Empty: none")]
	protected string m_sSupportSignal;

	[Attribute(defvalue: "", uiwidget: UIWidgets.EditBox, desc: "Animation signal of the crank that winds the support wheel out: follows the one above when the trailer is left, goes before it when it is coupled. Empty: none")]
	protected string m_sCrankSignal;

	[Attribute(defvalue: "1.5", desc: "Seconds between the two signals, as long as each of the two movements")]
	protected float m_fCrankTime;

	[RplProp(onRplName: "OnCoupledChanged")]
	protected RplId m_TruckId = RplId.Invalid();

	protected static ref array<Andx_CoreTrailerComponent> s_aAll = {};
	protected static const float TOLERANCE = 0.4; // metres that may be left when the trailer cannot be pulled any closer
	protected static const float CLOSE = 0.03;
	protected static const float PULL_SPEED = 1.2; // metres per second
	protected static const float PATIENCE = 6; // seconds
	protected static const float INTERVAL = 0.25;
	protected static const float MAX_PITCH = 15; // degrees a semitrailer can nod on the fifth wheel
	protected static const float MAX_ROLL = 4; // degrees it can lean to the side: the truck keeps it upright

	protected PhysicsJoint m_Joint;
	protected IEntity m_JointTruck;
	protected bool m_bJoined; // the eye has reached the coupling
	protected float m_fTimer;
	protected float m_fPull;
	protected VehicleWheeledSimulation m_Simulation;
	protected CarControllerComponent m_Controller;
	protected SignalsManagerComponent m_Signals;
	protected BaseLightManagerComponent m_Lights;
	protected int m_iSupportSignal = -1;
	protected int m_iCrankSignal = -1;

	//------------------------------------------------------------------------------------------------
	//! Trailer behind this truck, if it has one
	static Andx_CoreTrailerComponent FindBehind(notnull IEntity truck)
	{
		RplId id = Andx_CoreVehicle.ToId(truck);
		foreach (Andx_CoreTrailerComponent trailer : s_aAll)
		{
			if (trailer && trailer.IsCoupled() && trailer.m_TruckId == id)
				return trailer;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	bool IsCoupled()
	{
		return m_TruckId.IsValid();
	}

	//------------------------------------------------------------------------------------------------
	IEntity GetTruck()
	{
		return Andx_CoreVehicle.FromId(m_TruckId);
	}

	//------------------------------------------------------------------------------------------------
	vector GetEyePosition()
	{
		return GetOwner().CoordToParent(m_vEye);
	}

	//------------------------------------------------------------------------------------------------
	Andx_CoreHitchComponent FindHitch()
	{
		return Andx_CoreHitchComponent.FindNear(GetEyePosition(), GetOwner().GetOrigin(), m_fReach, m_eType, GetMass());
	}

	//------------------------------------------------------------------------------------------------
	float GetMass()
	{
		Physics physics = GetOwner().GetPhysics();
		if (!physics)
			return 0;

		return physics.GetMass();
	}

	//------------------------------------------------------------------------------------------------
	//! \return why this trailer cannot be hitched to the coupling, empty if it can
	string GetObstacle(notnull Andx_CoreHitchComponent hitch)
	{
		return hitch.GetObstacle(m_eType, GetMass());
	}

	//------------------------------------------------------------------------------------------------
	//! Server
	void Couple(notnull IEntity truck)
	{
		m_TruckId = Andx_CoreVehicle.ToId(truck);
		m_fTimer = 0;
		OnCoupledChanged();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Server
	void Uncouple()
	{
		if (!IsCoupled())
			return;

		m_TruckId = RplId.Invalid();
		RplComponent rpl = RplComponent.Cast(GetOwner().FindComponent(RplComponent));
		if (rpl && !rpl.IsOwner())
			rpl.Give(RplIdentity.Local());

		OnCoupledChanged();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnCoupledChanged()
	{
		MoveSupport();
		if (!IsCoupled())
			Release();
	}

	//------------------------------------------------------------------------------------------------
	//! Each computer moves the support wheel by itself. With a crank in two steps: down and wound out, or wound in and up
	protected void MoveSupport()
	{
		if (!m_Signals || m_iSupportSignal < 0)
			return;

		if (m_iCrankSignal < 0)
		{
			m_Signals.SetSignalValue(m_iSupportSignal, !IsCoupled());
			return;
		}

		if (IsCoupled())
			m_Signals.SetSignalValue(m_iCrankSignal, 0);
		else
			m_Signals.SetSignalValue(m_iSupportSignal, 1);

		GetGame().GetCallqueue().Remove(FinishSupport);
		GetGame().GetCallqueue().CallLater(FinishSupport, m_fCrankTime * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void FinishSupport()
	{
		if (IsCoupled())
			m_Signals.SetSignalValue(m_iSupportSignal, 0);
		else
			m_Signals.SetSignalValue(m_iCrankSignal, 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void Release()
	{
		DropJoint();
		m_bJoined = false;
		m_JointTruck = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void DropJoint()
	{
		if (m_Joint)
			m_Joint.Destroy();

		m_Joint = null;
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (GetGame().InPlayMode())
			SetEventMask(owner, EntityEvent.INIT | EntityEvent.FIXEDFRAME | EntityEvent.SIMULATE | EntityEvent.POSTSIMULATE);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		s_aAll.Insert(this);
		m_Simulation = VehicleWheeledSimulation.Cast(owner.FindComponent(VehicleWheeledSimulation));
		BaseVehicleNodeComponent node = BaseVehicleNodeComponent.Cast(owner.FindComponent(BaseVehicleNodeComponent));
		if (node)
			m_Controller = CarControllerComponent.Cast(node.FindComponent(CarControllerComponent));

		m_Lights = BaseLightManagerComponent.Cast(owner.FindComponent(BaseLightManagerComponent));
		m_Signals = SignalsManagerComponent.Cast(owner.FindComponent(SignalsManagerComponent));
		if (m_Signals && !m_sSupportSignal.IsEmpty())
			m_iSupportSignal = m_Signals.AddOrFindSignal(m_sSupportSignal);

		if (m_Signals && !m_sCrankSignal.IsEmpty())
			m_iCrankSignal = m_Signals.AddOrFindSignal(m_sCrankSignal);

		LockDriver(owner);
		OnCoupledChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! The engine wants every car to have a driver's seat. Nobody may use this one, soldiers of the computer included
	protected void LockDriver(IEntity owner)
	{
		BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(owner.FindComponent(BaseCompartmentManagerComponent));
		if (!manager)
			return;

		array<BaseCompartmentSlot> slots = {};
		manager.GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (PilotCompartmentSlot.Cast(slot))
				slot.SetCompartmentAccessible(false);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The driver's machine and always the server too: it repeats the drive with the driver's inputs and corrects what differs
	protected static bool IsSimulatedHere(IEntity entity)
	{
		if (Replication.IsServer())
			return true;

		RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
		return !rpl || rpl.IsOwner();
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFixedFrame(IEntity owner, float timeSlice)
	{
		m_fTimer -= timeSlice;
		bool due = m_fTimer <= 0;
		if (due)
			m_fTimer = INTERVAL;

		if (Replication.IsServer() && IsCoupled())
		{
			FollowOwner(owner);
			if (due)
				Watch(owner);
		}

		if (!m_Simulation || !m_Simulation.IsValid() || !IsSimulatedHere(owner))
		{
			Release();
			return;
		}

		SlideSupport();

		IEntity truck = GetTruck();
		if (!truck || !IsSimulatedHere(truck))
		{
			Release();
			// while both change hands the truck can be gone a few frames before the trailer: it rolls on, or it would stay behind and leap
			if (truck)
				Brake(0, false);
			else
				Brake(1, true);

			return;
		}

		if (!m_bJoined || m_JointTruck != truck)
		{
			Join(owner, truck, timeSlice);
			return;
		}

		VehicleWheeledSimulation simulation = VehicleWheeledSimulation.Cast(truck.FindComponent(VehicleWheeledSimulation));
		if (simulation && simulation.IsValid())
			Brake(simulation.GetBrake(), simulation.IsHandbrakeOn());

		Physics physics = owner.GetPhysics();
		if (physics && !physics.IsActive() && truck.GetPhysics() && truck.GetPhysics().IsActive())
			physics.SetActive(ActiveState.ACTIVE);

		LimitAngle(owner, truck);
	}

	//------------------------------------------------------------------------------------------------
	//! In every step: the small wheels of the support wheel have no grip
	protected void SlideSupport()
	{
		for (int wheel = m_iSupportWheel, count = m_Simulation.WheelCount(); wheel < count; wheel++)
		{
			m_Simulation.WheelTyreSetLateralFrictionState(wheel, 0.01);
			m_Simulation.WheelTyreSetLongitudinalFrictionState(wheel, 0.01);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Before every step of the physics, of which there can be several in a frame or none.
	//! A client has the joint only during the step: messages from the server may turn the truck into a body the client no longer moves,
	//! and the game crashes in the next step if a joint still holds it. It tells nobody before.
	//! The server always moves both and keeps its joint, so that parked trailers can sleep.
	override void EOnSimulate(IEntity owner, float timeSlice)
	{
		if (!m_bJoined || m_Joint)
			return;

		if (m_JointTruck && IsSimulatedHere(owner) && IsSimulatedHere(m_JointTruck) && !m_JointTruck.GetPhysics().IsKinematic() && !owner.GetPhysics().IsKinematic())
			m_Joint = CreateJoint(owner, m_JointTruck);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnPostSimulate(IEntity owner, float timeSlice)
	{
		if (!KeepsJoint())
			DropJoint();
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the joint may stay until the next step of the physics. Never on a client, see EOnSimulate
	protected bool KeepsJoint()
	{
		return Replication.IsServer();
	}

	//------------------------------------------------------------------------------------------------
	//! Coupled bodies do not collide with each other. Without this the trailer would fold into the truck in reverse
	protected void LimitAngle(IEntity owner, IEntity truck)
	{
		vector up = truck.GetWorldTransformAxis(1);
		vector ahead = truck.GetWorldTransformAxis(2);
		vector forward = owner.GetWorldTransformAxis(2);
		forward = (forward - up * vector.Dot(forward, up)).Normalized();
		float excess = Math.Acos(Math.Clamp(vector.Dot(forward, ahead), -1, 1)) - m_fMaxAngle * Math.DEG2RAD;
		if (excess <= 0)
			return;

		// axis that turns the trailer back behind the truck
		vector axis = up;
		if (vector.Dot(SCR_Math3D.Cross(forward, ahead), up) < 0)
			axis = -up;

		Physics physics = owner.GetPhysics();
		Physics truckPhysics = truck.GetPhysics();
		vector turn = physics.GetAngularVelocity();
		vector relative = turn - truckPhysics.GetAngularVelocity();

		// from here on the truck pushes the trailer sideways over its tyres: without help a high one would tip over
		vector along = owner.GetWorldTransformAxis(2);
		float lean = Math.Asin(Math.Clamp(vector.Dot(owner.GetWorldTransformAxis(0), up), -1, 1));
		float upright = -lean * 2 - vector.Dot(relative, along);
		if (upright * lean >= 0)
			upright = 0;

		float missing = Math.Max(Math.Min(excess * 3, 0.6) - vector.Dot(relative, axis), 0);
		if (missing == 0 && upright == 0)
			return;

		turn += axis * missing + along * upright;
		vector eye = GetEyePosition();
		physics.SetAngularVelocity(turn);
		physics.SetVelocity(truckPhysics.GetVelocityAt(eye) + SCR_Math3D.Cross(turn, owner.CoordToParent(physics.GetCenterOfMass()) - eye));
	}

	//------------------------------------------------------------------------------------------------
	protected void Brake(float strength, bool handbrake)
	{
		if (m_Controller && m_Controller.GetPersistentHandBrake() != handbrake)
			m_Controller.SetPersistentHandBrake(handbrake);

		m_Simulation.SetBreak(strength, handbrake);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: keep trailer and truck on the same machine. In every step, so that both change hands together
	protected void FollowOwner(IEntity owner)
	{
		IEntity truck = GetTruck();
		if (!truck)
			return;

		RplComponent mine = RplComponent.Cast(owner.FindComponent(RplComponent));
		RplComponent its = RplComponent.Cast(truck.FindComponent(RplComponent));
		if (!mine || !its)
			return;

		RplIdentity wanted = Replication.FindOwner(its.Id());
		if (Replication.FindOwner(mine.Id()) != wanted)
			mine.Give(wanted);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: end the connection when the truck is gone, copy the lights
	protected void Watch(IEntity owner)
	{
		if (!IsCoupled())
			return;

		IEntity truck = GetTruck();
		if (!truck || Andx_CoreVehicle.IsWreck(truck) || Andx_CoreVehicle.IsWreck(owner))
		{
			Uncouple();
			SetLights(null);
			return;
		}

		SetLights(BaseLightManagerComponent.Cast(truck.FindComponent(BaseLightManagerComponent)));
	}

	//------------------------------------------------------------------------------------------------
	//! Tail lamps, brake lamps and indicators do what those of the truck do
	protected void SetLights(BaseLightManagerComponent truck)
	{
		if (!m_Lights)
			return;

		Copy(truck, ELightType.Head, ELightType.Rear);
		Copy(truck, ELightType.Brake, ELightType.Brake);
		Copy(truck, ELightType.Hazard, ELightType.Hazard);
		Copy(truck, ELightType.Hazard, ELightType.Hazard, 0);
		Copy(truck, ELightType.Hazard, ELightType.Hazard, 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void Copy(BaseLightManagerComponent truck, ELightType from, ELightType to, int side = -1)
	{
		bool on = truck && truck.GetLightsState(from, side);
		if (m_Lights.GetLightsState(to, side) != on)
			m_Lights.SetLightsState(to, on, side);
	}

	//------------------------------------------------------------------------------------------------
	//! Machine that simulates both: roll the eye to the coupling and join them. The axle stays where it is as far as possible.
	//! Moved by speed, not by a jump, so nobody sees it leap.
	protected void Join(IEntity owner, IEntity truck, float timeSlice)
	{
		Andx_CoreHitchComponent hitch = Andx_CoreHitchComponent.Cast(truck.FindComponent(Andx_CoreHitchComponent));
		Physics physics = owner.GetPhysics();
		Physics truckPhysics = truck.GetPhysics();
		if (!hitch || !physics || !truckPhysics || !physics.IsDynamic() || !truckPhysics.IsDynamic())
			return;

		if (m_JointTruck != truck)
		{
			Release();
			m_JointTruck = truck;
			m_fPull = 0;
		}

		m_fPull += timeSlice;
		vector gap = hitch.GetWorldPosition() - GetEyePosition();
		if (gap.Length() > CLOSE && m_fPull < PATIENCE)
		{
			Brake(0, false);
			vector forward = owner.GetWorldTransformAxis(2);
			vector wanted = (hitch.GetWorldPosition() - owner.CoordToParent(Vector(0, m_vEye[1], 0))).Normalized();
			vector pull = gap * 4;
			if (pull.Length() > PULL_SPEED)
				pull = pull.Normalized() * PULL_SPEED;

			// turning moves the eye as well, so only the part along the drawbar is left for the axle
			physics.SetActive(ActiveState.ACTIVE);
			physics.SetAngularVelocity(SCR_Math3D.Cross(forward, wanted) * 4);
			physics.SetVelocity(truckPhysics.GetVelocityAt(hitch.GetWorldPosition()) + forward * vector.Dot(pull, forward) + vector.Up * pull[1]);
			return;
		}

		if (gap.Length() > TOLERANCE)
		{
			// something is in the way
			if (Replication.IsServer())
				Uncouple();

			return;
		}

		m_bJoined = true;
		physics.SetActive(ActiveState.ACTIVE);
		truckPhysics.SetActive(ActiveState.ACTIVE);
	}

	//------------------------------------------------------------------------------------------------
	//! The joints count from the centres of mass
	protected PhysicsJoint CreateJoint(IEntity owner, IEntity truck)
	{
		Andx_CoreHitchComponent hitch = Andx_CoreHitchComponent.Cast(truck.FindComponent(Andx_CoreHitchComponent));
		vector onTruck = hitch.GetPosition() - truck.GetPhysics().GetCenterOfMass();
		vector onTrailer = m_vEye - owner.GetPhysics().GetCenterOfMass();
		if (m_eType != Andx_CoreHitchType.FIFTH_WHEEL)
			return PhysicsJoint.CreateBallSocket(truck, owner, onTruck, onTrailer, true);

		// first axis of the joint is the upright one, the only one that may turn all the way
		vector truckSide[4] = {vector.Up, vector.Forward, vector.Right, onTruck};
		vector trailerSide[4] = {vector.Up, vector.Forward, vector.Right, onTrailer};
		Physics6DOFJoint joint = PhysicsJoint.Create6DOF(truck, owner, truckSide, trailerSide, true);
		for (int axis = 0; axis < 3; axis++)
			joint.SetLimit(axis, 0, 0);

		vector limits = Vector(179, MAX_ROLL, MAX_PITCH) * Math.DEG2RAD;
		joint.SetAngularLimits(-limits, limits);
		return joint;
	}

	//------------------------------------------------------------------------------------------------
	//! Distance between eye and coupling, for tests
	float GetGap()
	{
		IEntity truck = GetTruck();
		if (!truck)
			return -1;

		return vector.Distance(GetEyePosition(), Andx_CoreHitchComponent.Cast(truck.FindComponent(Andx_CoreHitchComponent)).GetWorldPosition());
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(FinishSupport);

		Release();
		s_aAll.RemoveItem(this);
		super.OnDelete(owner);
	}
}

//! Action at the drawbar
class Andx_CoreCoupleAction : ScriptedUserAction
{
	protected Andx_CoreTrailerComponent m_Trailer;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Trailer = Andx_CoreTrailerComponent.Cast(pOwnerEntity.FindComponent(Andx_CoreTrailerComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		return m_Trailer && character && !character.IsInVehicle() && !Andx_CoreVehicle.IsWreck(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (!m_Trailer)
			return false;

		IEntity truck = m_Trailer.GetTruck();
		if (m_Trailer.IsCoupled())
		{
			if (!truck || !truck.GetPhysics() || truck.GetPhysics().GetVelocity().Length() < 1)
				return true;

			SetCannotPerformReason("Truck is moving");
			return false;
		}

		Andx_CoreHitchComponent hitch = m_Trailer.FindHitch();
		string obstacle = "Back a truck up to the trailer";
		if (hitch)
			obstacle = m_Trailer.GetObstacle(hitch);

		if (obstacle.IsEmpty())
			return true;

		SetCannotPerformReason(obstacle);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!m_Trailer || !Replication.IsServer())
			return;

		if (m_Trailer.IsCoupled())
		{
			m_Trailer.Uncouple();
			return;
		}

		Andx_CoreHitchComponent hitch = m_Trailer.FindHitch();
		if (hitch && m_Trailer.GetObstacle(hitch).IsEmpty())
			m_Trailer.Couple(hitch.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (m_Trailer && m_Trailer.IsCoupled())
			outName = "Uncouple trailer";
		else
			outName = "Couple trailer";

		return true;
	}
}
