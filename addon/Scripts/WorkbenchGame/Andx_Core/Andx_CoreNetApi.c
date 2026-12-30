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
		if (cmd == "where")
			return Where(arg);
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
			bool done = component.Set(words[2], words[3].ToFloat());
			float value;
			component.Get(words[2], value);
			return "set " + done + ", now " + value;
		}
		return "component not found";
	}

	protected static ref array<ref Resource> s_aVariants = {};
	protected Andx_CoreTrailerComponent m_Trailer;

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
