//! What a truck can tow with and what a trailer needs. Flags, because one truck may have more than one of them
enum Andx_CoreHitchType
{
	JAW = 1, //!< jaw with a pin for a drawbar eye, usual on trucks
	PINTLE = 2, //!< hook that closes around a ring (NATO)
	BALL = 4, //!< ball, for light trailers
	FIFTH_WHEEL = 8 //!< plate with a lock for the kingpin of a semitrailer
}

[ComponentEditorProps(category: "Andx/Core", description: "Coupling of a truck, where a trailer can be hitched")]
class Andx_CoreHitchComponentClass : ScriptComponentClass
{
}

//! Truck side of the coupling: knows where it is, what fits and how heavy it may be. Everything else is done by the trailer.
class Andx_CoreHitchComponent : ScriptComponent
{
	[Attribute(defvalue: "0 1 -4", uiwidget: UIWidgets.Coords, desc: "Middle of the coupling")]
	protected vector m_vPosition;

	[Attribute(defvalue: "1", uiwidget: UIWidgets.Flags, desc: "Trailers that fit", enums: ParamEnumArray.FromEnum(Andx_CoreHitchType))]
	protected Andx_CoreHitchType m_eTypes;

	[Attribute(defvalue: "0", uiwidget: UIWidgets.EditBox, desc: "Heaviest trailer in kg. 0: any")]
	protected float m_fMaxMass;

	protected static ref array<Andx_CoreHitchComponent> s_aAll = {};

	//------------------------------------------------------------------------------------------------
	vector GetPosition()
	{
		return m_vPosition;
	}

	//------------------------------------------------------------------------------------------------
	vector GetWorldPosition()
	{
		return GetOwner().CoordToParent(m_vPosition);
	}

	//------------------------------------------------------------------------------------------------
	//! \return why this trailer cannot be hitched here, empty if it can
	string GetObstacle(Andx_CoreHitchType type, float mass)
	{
		if (!(m_eTypes & type))
			return "Coupling does not fit";

		if (m_fMaxMass > 0 && mass > m_fMaxMass)
			return "Trailer is too heavy for this vehicle";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the closest free coupling within reach, seen from the drawbar and the axle of a trailer. One that fits comes before one that does not
	static Andx_CoreHitchComponent FindNear(vector eye, vector axle, float reach, Andx_CoreHitchType type, float mass)
	{
		Andx_CoreHitchComponent best;
		bool bestFits;
		float bestDistance;
		foreach (Andx_CoreHitchComponent hitch : s_aAll)
		{
			if (!hitch || !hitch.GetOwner())
				continue;

			vector position = hitch.GetWorldPosition();
			float distance = vector.Distance(eye, position);
			if (distance > reach || Andx_CoreVehicle.IsWreck(hitch.GetOwner()) || Andx_CoreTrailerComponent.FindBehind(hitch.GetOwner()))
				continue;

			// the trailer has to stand behind the truck, not beside or under it
			vector back = -hitch.GetOwner().GetWorldTransformAxis(2);
			if (vector.Dot(back, (axle - position).Normalized()) < 0.35)
				continue;

			bool fits = hitch.GetObstacle(type, mass).IsEmpty();
			if (best && (bestFits && !fits || bestFits == fits && distance >= bestDistance))
				continue;

			best = hitch;
			bestFits = fits;
			bestDistance = distance;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (GetGame().InPlayMode())
			s_aAll.Insert(this);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		s_aAll.RemoveItem(this);
		super.OnDelete(owner);
	}
}
