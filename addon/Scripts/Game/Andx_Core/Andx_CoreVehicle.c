//! Questions that every vehicle mod asks
class Andx_CoreVehicle
{
	protected static const float STANDING = 0.5; // m/s

	//------------------------------------------------------------------------------------------------
	//! \return true if the vehicle this entity belongs to is a wreck
	static bool IsWreck(notnull IEntity entity)
	{
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.Cast(entity.GetRootParent().FindComponent(SCR_DamageManagerComponent));
		return damage && damage.GetState() == EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the vehicle does not move, so that somebody can work on it
	static bool IsStanding(notnull IEntity vehicle)
	{
		Physics physics = vehicle.GetPhysics();
		return !physics || physics.GetVelocity().Length() < STANDING;
	}

	//------------------------------------------------------------------------------------------------
	//! Switches on the dashboard are for the driver. The game offers them to every seat of the same section, and different sections
	//! would stop the crew from changing seats.
	//! \return true if the user sits in the driver's seat of the vehicle that owns the action
	static bool IsDriver(IEntity user, notnull IEntity owner)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		if (!character || !character.IsInVehicle())
			return false;

		CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
		if (!access)
			return false;

		PilotCompartmentSlot seat = PilotCompartmentSlot.Cast(access.GetCompartment());
		return seat && seat.GetOwner().GetRootParent() == owner.GetRootParent();
	}

	//------------------------------------------------------------------------------------------------
	//! Entity with this network ID, null if it is not on this machine
	static IEntity FromId(RplId id)
	{
		if (!id.IsValid())
			return null;

		RplComponent rpl = RplComponent.Cast(Replication.FindItem(id));
		if (!rpl)
			return null;

		return rpl.GetEntity();
	}

	//------------------------------------------------------------------------------------------------
	//! Network ID of an entity, to be stored and sent
	static RplId ToId(IEntity entity)
	{
		if (!entity)
			return RplId.Invalid();

		RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
		if (!rpl)
			return RplId.Invalid();

		return rpl.Id();
	}
}
