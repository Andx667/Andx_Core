//! Remote functions for tools/workbench.py. Only compiled in Workbench, never part of the game.
class Andx_CoreToolRequest : JsonApiStruct
{
	string Cmd;
	string Arg;

	void Andx_CoreToolRequest()
	{
		RegV("Cmd");
		RegV("Arg");
	}
}

class Andx_CoreToolResponse : JsonApiStruct
{
	string Result;

	void Andx_CoreToolResponse()
	{
		RegV("Result");
	}
}

class Andx_CoreTool : NetApiHandler
{
	protected ref array<string> m_aFound;

	//------------------------------------------------------------------------------------------------
	override JsonApiStruct GetRequest()
	{
		return new Andx_CoreToolRequest();
	}

	//------------------------------------------------------------------------------------------------
	override JsonApiStruct GetResponse(JsonApiStruct request)
	{
		Andx_CoreToolRequest req = Andx_CoreToolRequest.Cast(request);
		Andx_CoreToolResponse response = new Andx_CoreToolResponse();
		response.Result = Run(req.Cmd, req.Arg);
		return response;
	}

	//------------------------------------------------------------------------------------------------
	protected string Run(string cmd, string arg)
	{
		if (cmd == "find")
			return Find(arg);
		if (cmd == "files")
			return Files(arg);
		if (cmd == "cat")
			return Cat(arg);
		if (cmd == "open")
		{
			Workbench.OpenModule(WorldEditor);
			WorldEditor editor = Workbench.GetModule(WorldEditor);
			return editor.SetOpenedResource(arg).ToString();
		}
		if (cmd == "play" || cmd == "stop")
		{
			WorldEditor editor = Workbench.GetModule(WorldEditor);
			if (cmd == "play")
				editor.SwitchToGameMode();
			else
				editor.SwitchToEditMode();
			return "ok";
		}
		if (cmd == "slot")
			return Slot(arg);
		if (cmd == "parts")
			return Parts(arg);
		if (cmd == "carried")
			return Carried(arg);
		if (cmd == "variant")
			return Variant(arg);
		if (cmd == "joint")
			return Joint(arg);
		if (cmd == "turntable")
			return Turntable(arg);
		if (cmd == "where")
			return Where(arg);
		if (cmd == "lamps")
			return Lamps(arg);
		if (cmd == "entries")
			return Entries(arg);
		if (cmd == "track")
			return Track(arg);
		if (cmd == "cloth")
			return Cloth(arg);
		if (cmd == "save")
			return Save(arg);
		if (cmd == "load")
			return Load();
		return "unknown command " + cmd;
	}

	//------------------------------------------------------------------------------------------------
	//! "x z": puts a parking slot of a vehicle depot there and asks it like the depot does whether it is taken. The log shows script errors
	protected string Slot(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		BaseWorld world = GetGame().GetWorld();
		if (!world || !GetGame().InPlayMode())
			return "not playing";
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		vector position = Vector(words[0].ToFloat(), 0, words[1].ToFloat());
		position[1] = world.GetSurfaceY(position[0], position[2]);
		params.Transform[3] = position;
		IEntity entity = GetGame().SpawnEntityPrefab(Resource.Load("{604E7BB9A76B7ED9}Prefabs/Systems/Compositions/EntitySpawnerSlot/EntitySpawnerSlot_Vehicle_Large.et"), world, params);
		SCR_EntitySpawnerSlotComponent slot = SCR_EntitySpawnerSlotComponent.Cast(entity.FindComponent(SCR_EntitySpawnerSlotComponent));
		int start = System.GetTickCount();
		bool taken = slot.IsOccupied();
		int time = System.GetTickCount(start);
		SCR_EntityHelper.DeleteEntityAndChildren(entity);
		return "taken " + taken + " in " + time + " ms";
	}

	//------------------------------------------------------------------------------------------------
	//! "prefab component attribute value": changes an attribute for everything spawned from this prefab until Workbench is closed. For tests without prefabs of their own
	protected string Variant(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		Resource resource = Resource.Load(words[0]);
		if (!resource.IsValid())
			return "prefab not found";
		s_aVariants.Insert(resource);
		IEntitySource source = resource.GetResource().ToEntitySource();
		for (int i = 0, count = source.GetComponentCount(); i < count; i++)
		{
			IEntityComponentSource component = source.GetComponent(i);
			if (component.GetClassName() != words[1])
				continue;
			// numbers, then ticks, then text: a wrong type is refused
			bool done = component.Set(words[2], words[3].ToFloat());
			if (!done)
				done = component.Set(words[2], words[3] == "1");
			if (!done)
				done = component.Set(words[2], words[3]);
			return "set " + done;
		}
		return "component not found";
	}

	protected static ref array<ref Resource> s_aVariants = {};
	protected Andx_CoreTrailerComponent m_Trailer;

	//------------------------------------------------------------------------------------------------
	//! "x z": every slot of the vehicle whose part can glow, and how bright it is now
	protected string Lamps(string arg)
	{
		IEntity vehicle = ClosestVehicle(arg);
		if (!vehicle)
			return "no vehicle";
		SlotManagerComponent manager = SlotManagerComponent.Cast(vehicle.FindComponent(SlotManagerComponent));
		array<EntitySlotInfo> slots = {};
		manager.GetSlotInfos(slots);
		string text;
		foreach (EntitySlotInfo slot : slots)
		{
			if (!slot.GetAttachedEntity())
				continue;
			ParametricMaterialInstanceComponent glow = ParametricMaterialInstanceComponent.Cast(slot.GetAttachedEntity().FindComponent(ParametricMaterialInstanceComponent));
			if (glow)
				text += slot.GetSourceName() + " " + glow.GetEmissiveM() + "\n";
		}
		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! "config list": classes in a list of a config, as they are with all loaded mods together
	protected string Entries(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		Resource resource = Resource.Load(words[0]);
		if (!resource || !resource.IsValid())
			return "cannot load";
		BaseContainerList list = resource.GetResource().ToBaseContainer().GetObjectArray(words[1]);
		if (!list)
			return "no such list";
		string text;
		for (int i = 0; i < list.Count(); i++)
			text += list.Get(i).GetClassName() + "\n";
		return text;
	}

	protected static IEntity s_Tracked;
	protected static float s_fTrackEnd;
	protected static ref array<string> s_aBones = {};
	protected static ref array<vector> s_aLow = {}, s_aHigh = {}, s_aTurnLow = {}, s_aTurnHigh = {};
	protected static ref array<float> s_aSmallest = {};

	//------------------------------------------------------------------------------------------------
	//! "x z seconds model": watches all bones of the attached part with this word in its model, every frame. Without arguments: how far
	//! each one went (metres), how far its axis turned (as a length, 2 is half a turn) and how small it got
	protected string Track(string arg)
	{
		string text;
		if (arg.IsEmpty())
		{
			foreach (int b, string name : s_aBones)
				text += string.Format("%1 %2 %3 %4\n", name, vector.Distance(s_aLow[b], s_aHigh[b]), vector.Distance(s_aTurnLow[b], s_aTurnHigh[b]), s_aSmallest[b]);
			return text;
		}
		array<string> words = {};
		arg.Split(" ", words, true);
		IEntity vehicle = ClosestVehicle(arg);
		s_Tracked = null;
		if (vehicle)
			s_Tracked = PartWith(vehicle, words[3]);
		if (!s_Tracked)
			return "no such part";
		s_Tracked.GetAnimation().GetBoneNames(s_aBones);
		s_aLow.Clear();
		s_aHigh.Clear();
		s_aTurnLow.Clear();
		s_aTurnHigh.Clear();
		s_aSmallest.Clear();
		s_fTrackEnd = System.GetTickCount() * 0.001 + words[2].ToFloat();
		GetGame().GetCallqueue().Remove(TrackStep);
		GetGame().GetCallqueue().CallLater(TrackStep, 0, true);
		return "watching " + s_aBones.Count() + " bones";
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity PartWith(IEntity parent, string word)
	{
		for (IEntity child = parent.GetChildren(); child; child = child.GetSibling())
		{
			if (child.GetVObject() && child.GetVObject().GetResourceName().Contains(word) && child.GetAnimation())
				return child;
			IEntity found = PartWith(child, word);
			if (found)
				return found;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void TrackStep()
	{
		if (!s_Tracked || System.GetTickCount() * 0.001 > s_fTrackEnd)
		{
			GetGame().GetCallqueue().Remove(TrackStep);
			return;
		}
		bool first = s_aLow.IsEmpty();
		foreach (int b, string name : s_aBones)
		{
			vector mat[4];
			s_Tracked.GetAnimation().GetBoneMatrix(s_Tracked.GetAnimation().GetBoneIndex(name), mat);
			float size = mat[2].Length();
			vector turn = mat[2];
			if (size > 0)
				turn = turn * (1 / size);
			if (first)
			{
				s_aLow.Insert(mat[3]);
				s_aHigh.Insert(mat[3]);
				s_aTurnLow.Insert(turn);
				s_aTurnHigh.Insert(turn);
				s_aSmallest.Insert(size);
				continue;
			}
			vector low = s_aLow[b], high = s_aHigh[b], turnLow = s_aTurnLow[b], turnHigh = s_aTurnHigh[b];
			for (int i = 0; i < 3; i++)
			{
				low[i] = Math.Min(low[i], mat[3][i]);
				high[i] = Math.Max(high[i], mat[3][i]);
				turnLow[i] = Math.Min(turnLow[i], turn[i]);
				turnHigh[i] = Math.Max(turnHigh[i], turn[i]);
			}
			s_aLow[b] = low;
			s_aHigh[b] = high;
			s_aTurnLow[b] = turnLow;
			s_aTurnHigh[b] = turnHigh;
			s_aSmallest[b] = Math.Min(s_aSmallest[b], size);
		}
	}

	protected static UUID s_SavedId;
	protected static ref PersistenceResultCallback s_Loaded;
	protected static string s_sLoaded;

	//------------------------------------------------------------------------------------------------
	//! "x z [flag] [wind from, degrees] [wind, m/s]": convoy flag of the closest vehicle, where each bone of the cloth is, counted from the vehicle
	protected string Cloth(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		IEntity vehicle = ClosestVehicle(arg);
		if (!vehicle)
			return "no vehicle";
		Andx_CoreFlagComponent flag = Andx_CoreFlagComponent.Cast(vehicle.FindComponent(Andx_CoreFlagComponent));
		if (flag && words.Count() > 2)
			flag.SetFlag(words[2].ToInt());
		TimeAndWeatherManagerEntity weather = ChimeraWorld.CastFrom(GetGame().GetWorld()).GetTimeAndWeatherManager();
		if (words.Count() > 4)
		{
			weather.SetWindDirectionOverride(true, words[3].ToFloat());
			weather.SetWindSpeedOverride(true, words[4].ToFloat());
		}
		string text = string.Format("wind %1 deg %2 m/s, vehicle %3 deg\n", weather.GetWindDirection(), weather.GetWindSpeed(), vehicle.GetYawPitchRoll()[0]);
		IEntity cloth = PartWith(vehicle, "Flag_1_2");
		if (!cloth)
			return text + "no cloth";
		array<string> names = {};
		cloth.GetAnimation().GetBoneNames(names);
		text += "cloth turned by " + cloth.GetLocalYawPitchRoll() + " fps " + System.GetFPS() + " time " + GetGame().GetWorld().GetWorldTime() + "\n";
		foreach (string name : names)
		{
			vector place[4];
			cloth.GetAnimation().GetBoneMatrix(cloth.GetAnimation().GetBoneIndex(name), place);
			text += name + " " + vehicle.CoordToLocal(cloth.CoordToParent(place[3])) + "\n";
		}
		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! "x z": writes the vehicle there as a saved game does and removes it. Needs a world with SCR_PersistenceSystem
	protected string Save(string arg)
	{
		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		IEntity vehicle = ClosestVehicle(arg);
		if (!persistence || !vehicle)
			return "no saved games in this world, or no vehicle";
		bool saved = persistence.Save(vehicle);
		s_SavedId = persistence.GetId(vehicle);
		persistence.StopTracking(vehicle, false);
		SCR_EntityHelper.DeleteEntityAndChildren(vehicle);
		s_sLoaded = "waiting";
		return "saved " + saved;
	}

	//------------------------------------------------------------------------------------------------
	//! Brings the vehicle of "save" back. A second call tells whether it is there
	protected string Load()
	{
		if (s_sLoaded != "waiting")
			return s_sLoaded;
		PersistenceSpawnRequest request = new PersistenceSpawnRequest();
		request.Include = {s_SavedId};
		request.Collection = PersistenceSystem.GetInstance().FindCollection("Vehicle");
		s_Loaded = new PersistenceResultCallback(OnLoaded);
		s_sLoaded = "asked";
		PersistenceSystem.GetInstance().RequestSpawn(request, s_Loaded);
		return s_sLoaded;
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnLoaded(EPersistenceStatusCode code, Managed result, bool isLast, Managed context)
	{
		s_sLoaded = typename.EnumToString(EPersistenceStatusCode, code) + " " + IEntity.Cast(result);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity ClosestVehicle(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		vector centre = Vector(words[0].ToFloat(), 1, words[1].ToFloat());
		m_aVehicles = {};
		GetGame().GetWorld().QueryEntitiesBySphere(centre, 15, OnAnyVehicle);
		IEntity closest;
		foreach (IEntity vehicle : m_aVehicles)
		{
			if (!closest || vector.DistanceXZ(vehicle.GetOrigin(), centre) < vector.DistanceXZ(closest.GetOrigin(), centre))
				closest = vehicle;
		}
		return closest;
	}

	//------------------------------------------------------------------------------------------------
	//! "x z radius [0/1]": every vehicle there, of any mod: prefab, position, km/h, handbrake the driver has set. 0 or 1 releases or sets that of the closest one
	protected string Where(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		vector centre = Vector(words[0].ToFloat(), 1, words[1].ToFloat());
		m_aVehicles = {};
		GetGame().GetWorld().QueryEntitiesBySphere(centre, words[2].ToFloat(), OnAnyVehicle);
		IEntity closest;
		foreach (IEntity vehicle : m_aVehicles)
		{
			if (!closest || vector.DistanceXZ(vehicle.GetOrigin(), centre) < vector.DistanceXZ(closest.GetOrigin(), centre))
				closest = vehicle;
		}
		string text;
		foreach (IEntity vehicle : m_aVehicles)
		{
			BaseVehicleNodeComponent node = BaseVehicleNodeComponent.Cast(vehicle.FindComponent(BaseVehicleNodeComponent));
			CarControllerComponent controller;
			if (node)
				controller = CarControllerComponent.Cast(node.FindComponent(CarControllerComponent));
			if (controller && vehicle == closest && words.Count() > 3)
				controller.SetPersistentHandBrake(words[3] == "1");
			text += FilePath.StripPath(EntityUtils.GetEntityPrefabName(vehicle)) + " " + vehicle.GetOrigin() + " km/h " + vehicle.GetPhysics().GetVelocity().Length() * 3.6 + " handbrake " + (controller && controller.GetPersistentHandBrake()) + "\n";
		}
		return text;
	}

	protected ref array<IEntity> m_aVehicles;

	//------------------------------------------------------------------------------------------------
	protected bool OnAnyVehicle(IEntity entity)
	{
		if (Vehicle.Cast(entity) && entity.GetPhysics() && !m_aVehicles.Contains(entity))
			m_aVehicles.Insert(entity);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! "x z radius [roll]": the coupled trailer there: gap, then yaw, pitch and roll against its truck in degrees, km/h. roll: tips it to the side with so many radians per second
	protected string Joint(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		m_Trailer = null;
		GetGame().GetWorld().QueryEntitiesBySphere(Vector(words[0].ToFloat(), 1, words[1].ToFloat()), words[2].ToFloat(), OnTrailer);
		if (!m_Trailer || !m_Trailer.GetTruck())
			return "no coupled trailer";
		IEntity trailer = m_Trailer.GetOwner();
		IEntity truck = m_Trailer.GetTruck();
		vector ahead = truck.VectorToLocal(trailer.GetWorldTransformAxis(2));
		vector side = truck.VectorToLocal(trailer.GetWorldTransformAxis(0));
		if (words.Count() > 3)
			trailer.GetPhysics().SetAngularVelocity(trailer.GetWorldTransformAxis(2) * words[3].ToFloat());
		return string.Format("%1 %2 %3 %4 %5 %6 %7", m_Trailer.GetGap(), Math.Atan2(ahead[0], ahead[2]) * Math.RAD2DEG, Math.Asin(Math.Clamp(ahead[1], -1, 1)) * Math.RAD2DEG, Math.Asin(Math.Clamp(side[1], -1, 1)) * Math.RAD2DEG, truck.GetPhysics().GetVelocity().Length() * 3.6, truck.GetOrigin()[0], truck.GetOrigin()[2]);
	}

	protected static Andx_CoreTurntableTrailerComponent s_Turntable;
	protected static bool s_bWatching;
	protected static float s_fLag, s_fGap, s_fTurn, s_fSpeed;
	protected static int s_iSteps;

	//------------------------------------------------------------------------------------------------
	//! "x z radius [couple|uncouple|lock|unlock|watch]": trailer with a turntable there. watch: follows it in every frame.
	//! Without arguments: the largest values since then, and the values now
	protected string Turntable(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		if (words.Count() >= 3)
		{
			s_Turntable = null;
			GetGame().GetWorld().QueryEntitiesBySphere(Vector(words[0].ToFloat(), GetGame().GetWorld().GetSurfaceY(words[0].ToFloat(), words[1].ToFloat()), words[1].ToFloat()), words[2].ToFloat(), OnTurntable);
		}
		if (!s_Turntable)
			return "no trailer with a turntable";

		string done;
		if (words.Count() > 3)
		{
			done = words[3] + " ";
			if (words[3] == "couple")
			{
				Andx_CoreHitchComponent hitch = s_Turntable.FindHitch();
				if (!hitch)
					return "no coupling in reach";
				string obstacle = s_Turntable.GetObstacle(hitch);
				if (!obstacle.IsEmpty())
					return obstacle;
				s_Turntable.Couple(hitch.GetOwner());
			}
			else if (words[3] == "uncouple")
			{
				s_Turntable.Uncouple();
			}
			else if (words[3] == "lock" || words[3] == "unlock")
			{
				string reason = s_Turntable.GetLockObstacle();
				if (!reason.IsEmpty())
					return reason;
				s_Turntable.SetLocked(words[3] == "lock");
			}
			else if (words[3] == "watch")
			{
				s_fLag = 0;
				s_fGap = 0;
				s_fTurn = 0;
				s_fSpeed = 0;
				s_iSteps = 0;
				if (!s_bWatching)
					GetGame().GetCallqueue().CallLater(WatchTurntable, 0, true);
				s_bWatching = true;
			}
		}

		float speed = s_Turntable.GetOwner().GetPhysics().GetVelocity().Length() * 3.6;
		string now = string.Format("now: drawbar %1 wheels %2 tilt %3 gap %4 m, %5 km/h, coupled %6 locked %7", s_Turntable.GetTurn(), WheelTurn(), s_Turntable.GetTilt(), s_Turntable.GetGap(), speed, s_Turntable.IsCoupled(), s_Turntable.IsLocked());
		string most = string.Format("largest in %1 frames: wheels behind drawbar %2, gap %3 m, drawbar %4, %5 km/h", s_iSteps, s_fLag, s_fGap, s_fTurn, s_fSpeed);
		return done + now + "\n" + most;
	}

	//------------------------------------------------------------------------------------------------
	//! Angle of the front wheels as the simulation has it
	protected static float WheelTurn()
	{
		SignalsManagerComponent signals = SignalsManagerComponent.Cast(s_Turntable.GetOwner().FindComponent(SignalsManagerComponent));
		int index = -1;
		if (signals)
			index = signals.FindSignal("steering0");
		if (index < 0)
			return 999;
		return signals.GetSignalValue(index);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WatchTurntable()
	{
		if (!s_Turntable || !s_Turntable.GetOwner() || !s_Turntable.GetOwner().GetPhysics())
			return;
		s_iSteps++;
		s_fLag = Math.Max(s_fLag, Math.AbsFloat(WheelTurn() - s_Turntable.GetTurn()));
		s_fGap = Math.Max(s_fGap, s_Turntable.GetGap());
		s_fTurn = Math.Max(s_fTurn, Math.AbsFloat(s_Turntable.GetTurn()));
		s_fSpeed = Math.Max(s_fSpeed, s_Turntable.GetOwner().GetPhysics().GetVelocity().Length() * 3.6);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnTurntable(IEntity entity)
	{
		Andx_CoreTurntableTrailerComponent trailer = Andx_CoreTurntableTrailerComponent.Cast(entity.FindComponent(Andx_CoreTurntableTrailerComponent));
		if (trailer)
			s_Turntable = trailer;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnTrailer(IEntity entity)
	{
		Andx_CoreTrailerComponent trailer = Andx_CoreTrailerComponent.Cast(entity.FindComponent(Andx_CoreTrailerComponent));
		if (trailer)
			m_Trailer = trailer;
		return true;
	}

	protected string m_sCarried;

	//------------------------------------------------------------------------------------------------
	//! "x z": every item to carry within 60 m, where it is and who carries it
	protected string Carried(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		m_sCarried = "";
		GetGame().GetWorld().QueryEntitiesBySphere(Vector(words[0].ToFloat(), 1, words[1].ToFloat()), 60, OnCarried);
		return m_sCarried;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnCarried(IEntity entity)
	{
		Andx_CoreCarriedComponent item = Andx_CoreCarriedComponent.Cast(entity.FindComponent(Andx_CoreCarriedComponent));
		if (item)
		{
			m_sCarried += item.Type().ToString() + " at " + entity.GetOrigin();
			if (item.GetCarrier())
				m_sCarried += " carried, from the carrier " + item.GetCarrier().CoordToLocal(entity.GetOrigin());
			m_sCarried += "\n";
		}
		return true;
	}

	protected IEntity m_Found;

	//------------------------------------------------------------------------------------------------
	//! "x z": every part attached to the vehicle there, with its model, visible or not, simulated or not
	protected string Parts(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		BaseWorld world = GetGame().GetWorld();
		vector position = Vector(words[0].ToFloat(), 0, words[1].ToFloat());
		position[1] = world.GetSurfaceY(position[0], position[2]) + 1;
		m_Found = null;
		world.QueryEntitiesBySphere(position, 5, OnVehicle);
		if (!m_Found)
			return "no vehicle";
		string text = "wreck " + Andx_CoreVehicle.IsWreck(m_Found) + "\n";
		ListParts(m_Found, text);
		return text;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnVehicle(IEntity entity)
	{
		if (!Vehicle.Cast(entity) || entity.GetParent())
			return true;
		m_Found = entity;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void ListParts(IEntity parent, inout string text)
	{
		for (IEntity child = parent.GetChildren(); child; child = child.GetSibling())
		{
			if (child.GetVObject())
			{
				text += FilePath.StripPath(child.GetVObject().GetResourceName()) + " visible " + ((child.GetFlags() & EntityFlags.VISIBLE) != 0);
				if (child.GetPhysics())
					text += " physics " + child.GetPhysics().GetSimulationState();
				text += "\n";
			}
			ListParts(child, text);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! "ext word word": resources with this extension whose path contains every word
	protected string Find(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		SearchResourcesFilter filter = new SearchResourcesFilter();
		filter.fileExtensions = {words[0]};
		words.RemoveOrdered(0);
		filter.searchStr = words;
		m_aFound = {};
		ResourceDatabase.SearchResources(filter, OnFound);
		string text;
		foreach (string path : m_aFound)
			text += path + "\n";
		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! "folder extension word": files whose path contains the word, scripts of the game included
	protected string Files(string arg)
	{
		array<string> words = {};
		arg.Split(" ", words, true);
		m_aFound = {};
		FileIO.FindFiles(OnFile, words[0], words[1]);
		string text;
		foreach (string path : m_aFound)
		{
			if (path.Contains(words[2]))
				text += path + "\n";
		}
		return m_aFound.Count().ToString() + " files\n" + text;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFile(string fileName, FileAttribute attributes = 0, string filesystem = string.Empty)
	{
		m_aFound.Insert(fileName);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFound(ResourceName name, string exactPath = "")
	{
		m_aFound.Insert(name);
	}

	//------------------------------------------------------------------------------------------------
	//! Copies a text file of the game into the profile folder, so that it can be read outside
	protected string Cat(string path)
	{
		FileHandle source = FileIO.OpenFile(path, FileMode.READ);
		if (!source)
			return "cannot open";
		FileHandle target = FileIO.OpenFile("$profile:cat.txt", FileMode.WRITE);
		string line;
		int count;
		while (source.ReadLine(line) >= 0)
		{
			target.WriteLine(line);
			count++;
		}
		source.Close();
		target.Close();
		return count.ToString() + " lines";
	}
}
