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
