[ComponentEditorProps(category: "Andx/Core", description: "Trailer with two axles, the front one on a turntable that the drawbar steers")]
class Andx_CoreTurntableTrailerComponentClass : Andx_CoreTrailerComponentClass
{
}

//! Trailer with a turntable. It is one vehicle: the drawbar is no body of its own, its direction follows from where the coupling is.
//! The front wheels are steered along it, and a joint keeps only the distance between turntable and coupling.
//! The prefab needs a kingpin axis in the middle of the turntable for the front axle, MaxSteeringAngle as m_fMaxTurn and m_iSupportWheel 4.
//! All angles are in degrees, positive to the right and upwards.
class Andx_CoreTurntableTrailerComponent : Andx_CoreTrailerComponent
{
	[Attribute(defvalue: "0 0.9 2", uiwidget: UIWidgets.Coords, desc: "Middle of the turntable, as high as the hinge of the drawbar. m_vEye is not used")]
	protected vector m_vTurntable;

	[Attribute(defvalue: "3.4", desc: "From the middle of the turntable to the eye, in metres, with the drawbar level")]
	protected float m_fDrawbar;

	[Attribute(defvalue: "0.9", desc: "From the middle of the turntable to the hinge of the drawbar, in metres")]
	protected float m_fHinge;

	[Attribute(defvalue: "4", desc: "Between the axles, in metres")]
	protected float m_fWheelbase;

	[Attribute(defvalue: "60", uiwidget: UIWidgets.EditBox, desc: "Degrees the turntable can turn to each side. Must be the MaxSteeringAngle of the front axle")]
	protected float m_fMaxTurn;

	[Attribute(defvalue: "-19", uiwidget: UIWidgets.EditBox, desc: "Degrees the drawbar hangs down while the trailer stands alone")]
	protected float m_fRestTilt;

	[Attribute(defvalue: "", uiwidget: UIWidgets.EditBox, desc: "Animation signal of the turntable, in degrees")]
	protected string m_sTurnSignal;

	[Attribute(defvalue: "", uiwidget: UIWidgets.EditBox, desc: "Animation signal of the drawbar, up and down, in degrees")]
	protected string m_sTiltSignal;

	[RplProp()]
	protected bool m_bLocked;

	[RplProp()]
	protected float m_fHeldTurn; // while the turntable is locked or the trailer stands alone

	protected static const float SWING_SPEED = 60; // degrees per second the drawbar is moved by hand
	protected static const float LOCK_ANGLE = 5; // degrees from straight up to which the bolt goes in
	protected static const float LOCK_SPEED = 1.5; // m/s, walking pace
	protected static const float UNLOCK_SPEED = 2.8; // m/s forwards at which a forgotten lock opens
	protected static const float STILL = 0.05; // m/s
	protected static const float FREE = 1; // metres and radians: more than can happen in one step

	protected float m_fTurn;
	protected float m_fTilt;
	protected bool m_bAimed;
	protected int m_iTurnSignal = -1;
	protected int m_iTiltSignal = -1;

	//------------------------------------------------------------------------------------------------
	//! Where the drawbar points, seen from the trailer
	float GetTurn()
	{
		return m_fTurn;
	}

	//------------------------------------------------------------------------------------------------
	float GetTilt()
	{
		return m_fTilt;
	}

	//------------------------------------------------------------------------------------------------
	float GetMaxTurn()
	{
		return m_fMaxTurn;
	}

	//------------------------------------------------------------------------------------------------
	bool IsLocked()
	{
		return m_bLocked;
	}

	//------------------------------------------------------------------------------------------------
	//! Middle of the turntable in the world
	vector GetPivotPosition()
	{
		return GetOwner().CoordToParent(m_vTurntable);
	}

	//------------------------------------------------------------------------------------------------
	override vector GetEyePosition()
	{
		float turn = m_fTurn * Math.DEG2RAD;
		float tilt = m_fTilt * Math.DEG2RAD;
		float swinging = m_fDrawbar - m_fHinge;
		float ahead = m_fHinge + swinging * Math.Cos(tilt);
		return GetOwner().CoordToParent(m_vTurntable + Vector(ahead * Math.Sin(turn), swinging * Math.Sin(tilt), ahead * Math.Cos(turn)));
	}

	//------------------------------------------------------------------------------------------------
	//! The drawbar can be swung to both sides, so a coupling fits if it is as far from the turntable as the drawbar is long
	override Andx_CoreHitchComponent FindHitch()
	{
		vector pivot = GetPivotPosition();
		Andx_CoreHitchComponent hitch = Andx_CoreHitchComponent.FindNear(pivot, GetOwner().GetOrigin(), m_fDrawbar + m_fReach, m_eType, GetMass());
		if (!hitch)
			return null;

		vector position = hitch.GetWorldPosition();
		vector place = GetOwner().CoordToLocal(position) - m_vTurntable;
		if (vector.Distance(position, pivot) < m_fDrawbar - m_fReach || Math.AbsFloat(Math.Atan2(place[0], place[2])) > m_fMaxTurn * Math.DEG2RAD)
			return null;

		return hitch;
	}

	//------------------------------------------------------------------------------------------------
	//! How much the distance between turntable and coupling differs from the length of the drawbar, for tests
	override float GetGap()
	{
		Andx_CoreHitchComponent hitch = GetHitch();
		if (!hitch)
			return -1;

		return Math.AbsFloat(vector.Distance(GetPivotPosition(), hitch.GetWorldPosition()) - m_fDrawbar);
	}

	//------------------------------------------------------------------------------------------------
	//! Coupling this trailer hangs on
	protected Andx_CoreHitchComponent GetHitch()
	{
		IEntity truck = GetTruck();
		if (!truck)
			return null;

		return Andx_CoreHitchComponent.Cast(truck.FindComponent(Andx_CoreHitchComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! Server. The drawbar stays as it is, the bolt is pulled
	override void Uncouple()
	{
		if (!IsCoupled())
			return;

		m_fHeldTurn = m_fTurn;
		m_bLocked = false;
		super.Uncouple();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: where the drawbar of a trailer without a truck points, for saved games
	void SetRestTurn(float turn)
	{
		if (IsCoupled())
			return;

		m_fHeldTurn = Math.Clamp(turn, -m_fMaxTurn, m_fMaxTurn);
		m_bAimed = false;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! \return why the bolt cannot be moved now, empty if it can
	string GetLockObstacle()
	{
		Physics physics = GetOwner().GetPhysics();
		if (physics && physics.GetVelocity().Length() > LOCK_SPEED)
			return "Trailer is moving";

		if (!m_bLocked && Math.AbsFloat(m_fTurn) > LOCK_ANGLE)
			return "Turntable is not straight";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Server. Locked, the trailer follows like one with a single axle and can be reversed.
	//! The bolt holds the angle the turntable has, so that nothing jumps
	void SetLocked(bool locked)
	{
		if (locked == m_bLocked || !IsCoupled())
			return;

		m_bLocked = locked;
		m_fHeldTurn = m_fTurn;
		DropJoint();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);

		if (m_Signals && !m_sTurnSignal.IsEmpty())
			m_iTurnSignal = m_Signals.AddOrFindSignal(m_sTurnSignal);

		if (m_Signals && !m_sTiltSignal.IsEmpty())
			m_iTiltSignal = m_Signals.AddOrFindSignal(m_sTiltSignal);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFixedFrame(IEntity owner, float timeSlice)
	{
		Aim(owner, timeSlice);
		if (m_bLocked && Replication.IsServer())
		{
			Physics physics = owner.GetPhysics();
			if (physics && vector.Dot(physics.GetVelocity(), owner.GetWorldTransformAxis(2)) > UNLOCK_SPEED)
				SetLocked(false);
		}

		super.EOnFixedFrame(owner, timeSlice);
		Steer(owner);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnSimulate(IEntity owner, float timeSlice)
	{
		Steer(owner);
		super.EOnSimulate(owner, timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	//! Every computer works out by itself where the drawbar points and shows it. By hand it only moves slowly
	protected void Aim(IEntity owner, float timeSlice)
	{
		float turn = m_fHeldTurn;
		float tilt = m_fRestTilt;
		if (IsCoupled())
		{
			Andx_CoreHitchComponent hitch = GetHitch();
			if (!hitch)
				return; // the truck is not on this computer yet

			vector place = owner.CoordToLocal(hitch.GetWorldPosition()) - m_vTurntable;
			tilt = Math.Asin(Math.Clamp(place[1] / (m_fDrawbar - m_fHinge), -0.7, 0.7)) * Math.RAD2DEG;
			if (!m_bLocked)
				turn = Math.Atan2(place[0], place[2]) * Math.RAD2DEG;
		}

		turn = Math.Clamp(turn, -m_fMaxTurn, m_fMaxTurn);
		if (m_bAimed && !m_bJoined)
		{
			float step = SWING_SPEED * timeSlice;
			turn = Math.Clamp(turn, m_fTurn - step, m_fTurn + step);
			tilt = Math.Clamp(tilt, m_fTilt - step, m_fTilt + step);
		}

		m_bAimed = true;
		m_fTurn = turn;
		m_fTilt = tilt;
		if (m_iTurnSignal >= 0)
			m_Signals.SetSignalValue(m_iTurnSignal, turn);

		if (m_iTiltSignal >= 0)
			m_Signals.SetSignalValue(m_iTiltSignal, tilt);
	}

	//------------------------------------------------------------------------------------------------
	//! In every step: a vehicle without a driver would steer by itself
	protected void Steer(IEntity owner)
	{
		if (m_Simulation && m_Simulation.IsValid() && IsSimulatedHere(owner))
			m_Simulation.SetSteering(m_fTurn / m_fMaxTurn);
	}

	//------------------------------------------------------------------------------------------------
	//! It stands on four wheels and has no support wheel
	override protected void SlideSupport()
	{
	}

	//------------------------------------------------------------------------------------------------
	//! The joint lies along the drawbar and has to turn with it. Only standing still it stays, so that parked trailers can sleep
	override protected bool KeepsJoint()
	{
		if (!super.KeepsJoint())
			return false;

		Physics physics = GetOwner().GetPhysics();
		if (!physics || !m_JointTruck || !m_JointTruck.GetPhysics())
			return false;

		return physics.GetVelocity().Length() < STILL && m_JointTruck.GetPhysics().GetVelocity().Length() < STILL;
	}

	//------------------------------------------------------------------------------------------------
	//! Holds the length of the drawbar and nothing else. With the turntable locked also the eye sideways, but never up and down:
	//! truck and trailer would lift each other on bumps
	override protected PhysicsJoint CreateJoint(IEntity owner, IEntity truck)
	{
		Andx_CoreHitchComponent hitch = Andx_CoreHitchComponent.Cast(truck.FindComponent(Andx_CoreHitchComponent));
		vector coupling = hitch.GetWorldPosition();
		vector pivot = GetPivotPosition();
		vector along = (coupling - pivot).Normalized();
		if (m_bLocked)
			along = owner.VectorToParent(Vector(Math.Sin(m_fHeldTurn * Math.DEG2RAD), 0, Math.Cos(m_fHeldTurn * Math.DEG2RAD)));

		vector side = SCR_Math3D.Cross(owner.GetWorldTransformAxis(1), along).Normalized();
		vector up = SCR_Math3D.Cross(along, side);

		// the same three axes seen from either body, the points count from the centres of mass
		vector truckSide[4];
		truckSide[0] = truck.VectorToLocal(along);
		truckSide[1] = truck.VectorToLocal(side);
		truckSide[2] = truck.VectorToLocal(up);
		truckSide[3] = hitch.GetPosition() - truck.GetPhysics().GetCenterOfMass();
		vector trailerSide[4];
		trailerSide[0] = owner.VectorToLocal(along);
		trailerSide[1] = owner.VectorToLocal(side);
		trailerSide[2] = owner.VectorToLocal(up);
		trailerSide[3] = owner.CoordToLocal(pivot + along * m_fDrawbar) - owner.GetPhysics().GetCenterOfMass();

		float sideways = FREE;
		if (m_bLocked)
			sideways = 0;

		Physics6DOFJoint joint = PhysicsJoint.Create6DOF(truck, owner, truckSide, trailerSide, true);
		joint.SetLimit(0, 0, 0);
		joint.SetLimit(1, -sideways, sideways);
		joint.SetLimit(2, -FREE, FREE);
		vector angles = Vector(FREE, FREE, FREE);
		joint.SetAngularLimits(-angles, angles);
		return joint;
	}

	//------------------------------------------------------------------------------------------------
	//! Two stops: of the turntable below the trailer, and of the drawbar at the truck (m_fMaxAngle)
	override protected void LimitAngle(IEntity owner, IEntity truck)
	{
		if (m_bLocked)
		{
			super.LimitAngle(owner, truck);
			return;
		}

		Andx_CoreHitchComponent hitch = Andx_CoreHitchComponent.Cast(truck.FindComponent(Andx_CoreHitchComponent));
		if (!hitch)
			return;

		Physics physics = owner.GetPhysics();
		Physics truckPhysics = truck.GetPhysics();
		vector up = owner.GetWorldTransformAxis(1);
		vector pivot = GetPivotPosition();
		vector coupling = hitch.GetWorldPosition();
		vector along = coupling - pivot;
		along = (along - up * vector.Dot(along, up)).Normalized();

		// how fast the drawbar turns, from the speeds of its two ends
		vector pivotSpeed = physics.GetVelocityAt(pivot);
		float drawbarTurn = vector.Dot(SCR_Math3D.Cross(along, truckPhysics.GetVelocityAt(coupling) - pivotSpeed), up) / m_fDrawbar;

		// turntable at its stop: the drawbar takes the trailer along
		float angle = AngleBetween(owner.GetWorldTransformAxis(2), along, up);
		float excess = Math.AbsFloat(angle) - m_fMaxTurn * Math.DEG2RAD;
		if (excess > 0)
		{
			float way = Math.Sign(angle);
			vector turn = physics.GetAngularVelocity();
			float missing = Math.Min(excess * 3, 0.6) - (vector.Dot(turn, up) - drawbarTurn) * way;
			if (missing > 0)
			{
				turn += up * (missing * way);
				physics.SetAngularVelocity(turn);
				physics.SetVelocity(pivotSpeed + SCR_Math3D.Cross(turn, owner.CoordToParent(physics.GetCenterOfMass()) - pivot));
			}
		}

		// drawbar at the truck: the front of the trailer is pushed back behind it
		angle = AngleBetween(along, truck.GetWorldTransformAxis(2), up);
		excess = Math.AbsFloat(angle) - m_fMaxAngle * Math.DEG2RAD;
		if (excess > 0)
		{
			float way2 = Math.Sign(angle);
			float missing2 = Math.Min(excess * 3, 0.6) - (drawbarTurn - vector.Dot(truckPhysics.GetAngularVelocity(), up)) * way2;
			if (missing2 > 0)
				physics.SetVelocity(physics.GetVelocity() - SCR_Math3D.Cross(up * (missing2 * way2), along) * m_fDrawbar);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return radians by which the first direction has to turn around the axis to point like the second
	protected static float AngleBetween(vector from, vector to, vector axis)
	{
		return Math.Atan2(vector.Dot(SCR_Math3D.Cross(from, to), axis), vector.Dot(from, to));
	}

	//------------------------------------------------------------------------------------------------
	//! First the drawbar swings to the coupling, then the trailer rolls the rest of the way, steered by its drawbar
	override protected void Join(IEntity owner, IEntity truck, float timeSlice)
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

		vector coupling = hitch.GetWorldPosition();
		vector place = owner.CoordToLocal(coupling) - m_vTurntable;
		float wanted = Math.Atan2(place[0], place[2]) * Math.RAD2DEG;
		if (Math.AbsFloat(wanted) > m_fMaxTurn + LOCK_ANGLE)
			wanted = m_fTurn; // out of reach, the patience below ends it
		else if (!m_bLocked && Math.AbsFloat(Math.Clamp(wanted, -m_fMaxTurn, m_fMaxTurn) - m_fTurn) > 1)
			return;

		m_fPull += timeSlice;
		vector pivot = GetPivotPosition();
		float gap = vector.Distance(pivot, coupling) - m_fDrawbar;
		if (Math.AbsFloat(gap) > CLOSE && m_fPull < PATIENCE)
		{
			Brake(0, false);
			vector along = (coupling - pivot).Normalized();
			vector forward = owner.GetWorldTransformAxis(2);
			vector up = owner.GetWorldTransformAxis(1);
			float speed = Math.Clamp(gap * 4, -PULL_SPEED, PULL_SPEED) + vector.Dot(truckPhysics.GetVelocityAt(coupling), along);
			vector turn = up * (speed * Math.Sin(m_fTurn * Math.DEG2RAD) / m_fWheelbase);
			vector rearAxle = pivot - forward * m_fWheelbase;
			vector falling = up * vector.Dot(physics.GetVelocity(), up);

			physics.SetActive(ActiveState.ACTIVE);
			physics.SetAngularVelocity(turn);
			physics.SetVelocity(forward * (speed * Math.Cos(m_fTurn * Math.DEG2RAD)) + SCR_Math3D.Cross(turn, owner.CoordToParent(physics.GetCenterOfMass()) - rearAxle) + falling);
			return;
		}

		if (Math.AbsFloat(gap) > TOLERANCE)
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
}

//! Bolt of the turntable, at the drawbar
class Andx_CoreTurntableLockAction : ScriptedUserAction
{
	protected Andx_CoreTurntableTrailerComponent m_Trailer;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Trailer = Andx_CoreTurntableTrailerComponent.Cast(pOwnerEntity.FindComponent(Andx_CoreTurntableTrailerComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		return m_Trailer && m_Trailer.IsCoupled() && character && !character.IsInVehicle() && !Andx_CoreVehicle.IsWreck(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (!m_Trailer)
			return false;

		string obstacle = m_Trailer.GetLockObstacle();
		if (obstacle.IsEmpty())
			return true;

		SetCannotPerformReason(obstacle);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (m_Trailer && Replication.IsServer() && m_Trailer.GetLockObstacle().IsEmpty())
			m_Trailer.SetLocked(!m_Trailer.IsLocked());
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (m_Trailer && m_Trailer.IsLocked())
			outName = "Unlock turntable";
		else
			outName = "Lock turntable for reversing";

		return true;
	}
}

//! Saved games: where the drawbar points. A saved trailer stands alone, so the bolt is never in
class Andx_CoreTurntableTrailerComponentSerializer : ScriptedComponentSerializer
{
	//------------------------------------------------------------------------------------------------
	override static typename GetTargetType()
	{
		return Andx_CoreTurntableTrailerComponent;
	}

	//------------------------------------------------------------------------------------------------
	override protected ESerializeResult Serialize(notnull IEntity owner, notnull GenericComponent component, notnull SaveContext context)
	{
		float turn = Andx_CoreTurntableTrailerComponent.Cast(component).GetTurn();
		context.WriteValue("version", 1);
		context.WriteValue("turn", turn);
		return ESerializeResult.OK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool Deserialize(notnull IEntity owner, notnull GenericComponent component, notnull LoadContext context)
	{
		int version;
		context.ReadValue("version", version);
		float turn;
		if (context.ReadValue("turn", turn))
			Andx_CoreTurntableTrailerComponent.Cast(component).SetRestTurn(turn);

		return true;
	}
}
