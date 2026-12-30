void main()
{
	Hive ce = CreateHive();
	if (ce)
		ce.InitOffline();
}

// One locked moonroom, or the hall with the landing craft
class ZombieRoom
{
	int m_Fewest;
	int m_Most;
	bool m_Filled;
	ref array<vector> m_Spots = new array<vector>;
};

// Zombies behind the keycard doors of the moonrooms, the Moon mod's own seven types. The server's own zombie zones only work on the surface.
// A room gets its zombies when a player comes near, and they are all removed when nobody has been down there for 10 minutes
class RoomZombies
{
	static const float FLOOR_HEIGHT = 36.9;
	static const float TOO_HIGH = 39.3;
	static const float FILL_AT = 60;
	static const float KEEP_CLEAR = 15;
	static const int AWAY = 600000;

	protected ref array<ref ZombieRoom> m_Rooms = new array<ref ZombieRoom>;
	protected ref TStringArray m_Types = new TStringArray;
	protected ref array<EntityAI> m_Made = new array<EntityAI>;
	protected ref array<vector> m_Stood = new array<vector>;
	protected ref array<vector> m_Before = new array<vector>;
	protected int m_LastVisit;

	void RoomZombies()
	{
		string types = "Zombie_Astro_Default Zombie_Astro_OffshoreWorker Zombie_Astro_Paramedic Zombie_Astro_BlueCollar Zombie_Astro_Mechanic Zombie_Astro_Firefighter Zombie_Astro_HeavyIndustry";
		types.Split(" ", m_Types);
		// fewest, most, places to stand (x z)
		// level 1, yellow doors
		Room(1, 2, "9437 780 9439.5 780.5 9436.5 781.5 9440 783 9436.5 783.5 9438.5 784.5");
		Room(1, 2, "9452.5 735 9458 734.5 9454.5 735 9452 737 9457 738.5 9455.5 738.5");
		Room(1, 2, "9457.5 754 9455.5 753 9457.5 748 9455.5 748");
		Room(1, 2, "9465.5 738.5 9462 738.5 9463.5 738.5");
		Room(1, 2, "9517 839.5 9517 837.5");
		Room(1, 2, "9528.5 842.5 9526.5 842.5 9521 840.5 9528.5 839 9527 838.5");
		Room(1, 2, "9535 783 9533 783");
		Room(1, 2, "9546 753.5 9540 754 9541.5 753.5 9546 752 9546 750.5 9542.5 752");
		Room(1, 2, "9568.5 798 9564.5 798 9566.5 798 9565.5 796 9567.5 795 9566 794.5");
		// level 2, red doors
		Room(1, 2, "9436.5 735.5 9438.5 736.5 9436.5 737.5 9441 739 9439.5 738.5");
		Room(1, 2, "9452 754 9448.5 753.5 9451.5 750 9449.5 750");
		Room(1, 2, "9464.5 798 9463 798 9468.5 793 9461.5 797 9465 796 9465 794.5");
		Room(1, 2, "9497.5 827.5 9495 827.5");
		Room(1, 2, "9517 735 9515.5 735 9516.5 738.5 9514.5 738.5");
		Room(1, 2, "9513.5 782 9513.5 784 9520 780 9519.5 782.5 9517.5 783.5");
		Room(1, 2, "9532.5 738.5 9534.5 738.5");
		Room(1, 2, "9584 780.5 9584 782");
		// level 3, green doors
		Room(1, 2, "9484.5 799 9479 798 9480 796.5 9480 793 9478 796.5");
		Room(1, 2, "9484 824 9480 829 9479.5 826 9478.5 829 9478.5 824.5 9484 827.5");
		Room(1, 2, "9503.5 754 9501.5 753.5 9500.5 751.5 9500.5 750");
		Room(1, 2, "9508 753.5 9509.5 753.5 9507 752 9506.5 750.5");
		Room(1, 2, "9561 779.5 9559.5 780 9558 781 9554.5 784.5 9557 779.5 9558.5 782.5");
		// level 4, the hall with the landing craft
		Room(5, 7, "9462 709 9561 696 9502 691 9530 709 9477 690 9489 709 9541 691 9521 691 9463 694 9549 702 9489 695 9475 702");
	}

	protected void Room(int fewest, int most, string spots)
	{
		ZombieRoom room = new ZombieRoom;
		room.m_Fewest = fewest;
		room.m_Most = most;
		TStringArray list = new TStringArray;
		spots.Split(" ", list);
		for (int i = 0; i + 1 < list.Count(); i = i + 2)
			room.m_Spots.Insert(Vector(list[i].ToFloat(), FLOOR_HEIGHT, list[i + 1].ToFloat()));
		m_Rooms.Insert(room);
	}

	// every 2 seconds
	void Tick(array<Man> players)
	{
		int now = GetGame().GetTime();
		foreach (Man man : players)
		{
			if (!man || !man.IsAlive() || !IsDownThere(man.GetPosition()))
				continue;
			m_LastVisit = now;
			foreach (ZombieRoom room : m_Rooms)
			{
				if (!room.m_Filled && Nearest(room, man.GetPosition()) < FILL_AT)
					Fill(room, players);
			}
		}
		if (m_Made.Count() > 0 && now - m_LastVisit > AWAY)
			Clear();
	}

	// Every frame. When a zombie jumps or steps off something, the game may put it on the ground far above the rooms: it goes back to where it was a step before.
	// Nothing to stand on down there is higher than 38.8
	void HoldDown()
	{
		for (int i = 0; i < m_Made.Count(); i++)
		{
			EntityAI zombie = m_Made[i];
			if (!zombie)
				continue;
			vector pos = zombie.GetPosition();
			if (pos[1] > TOO_HIGH)
			{
				SetVelocity(zombie, vector.Zero);
				zombie.SetPosition(m_Before[i]);
				m_Stood[i] = m_Before[i];
				continue;
			}
			vector last = m_Stood[i];
			last[1] = pos[1];
			if (vector.DistanceSq(pos, last) < 1)
				continue;
			m_Before[i] = m_Stood[i];
			m_Stood[i] = pos;
		}
	}

	// the ground above is at 65 metres or higher
	protected bool IsDownThere(vector pos)
	{
		return pos[1] < 60 && pos[0] > 9400 && pos[0] < 9660 && pos[2] > 650 && pos[2] < 870;
	}

	protected float Nearest(ZombieRoom room, vector pos)
	{
		float best = 1000;
		foreach (vector spot : room.m_Spots)
			best = Math.Min(best, vector.Distance(spot, pos));
		return best;
	}

	protected void Fill(ZombieRoom room, array<Man> players)
	{
		room.m_Filled = true;
		array<vector> spots = new array<vector>;
		spots.Copy(room.m_Spots);
		int count = Math.RandomIntInclusive(room.m_Fewest, room.m_Most);
		while (count > 0 && spots.Count() > 0)
		{
			int k = spots.GetRandomIndex();
			vector spot = spots[k];
			spots.Remove(k);
			if (!IsClear(players, spot))
				continue;
			Make(m_Types.GetRandomElement(), spot);
			count = count - 1;
		}
	}

	// nobody should see one appear, for instance after logging in down there
	protected bool IsClear(array<Man> players, vector spot)
	{
		foreach (Man man : players)
		{
			if (man && vector.Distance(man.GetPosition(), spot) < KEEP_CLEAR)
				return false;
		}
		return true;
	}

	protected void Make(string type, vector spot)
	{
		// keep the height: the default would put it on the ground above
		int flags = ECE_CREATEPHYSICS | ECE_INITAI | ECE_EQUIP | ECE_KEEPHEIGHT | ECE_NOLIFETIME;
		EntityAI zombie = EntityAI.Cast(GetGame().CreateObjectEx(type, spot, flags));
		if (!zombie)
			return;
		zombie.SetOrientation(Vector(Math.RandomFloat(0, 360), 0, 0));
		m_Made.Insert(zombie);
		m_Stood.Insert(spot);
		m_Before.Insert(spot);
	}

	protected void Clear()
	{
		foreach (EntityAI zombie : m_Made)
		{
			if (zombie)
				GetGame().ObjectDelete(zombie);
		}
		m_Made.Clear();
		m_Stood.Clear();
		m_Before.Clear();
		foreach (ZombieRoom room : m_Rooms)
			room.m_Filled = false;
	}
};

class CustomMission: MissionServer
{
	protected ref array<vector> m_MoonSpawns;
	protected ref array<Man> m_HelmetPlayers;
	protected ref array<EntityAI> m_HelmetNear;
	protected float m_HelmetTimer;
	protected ref array<EntityAI> m_Bodies;
	protected ref array<int> m_BodyTimes;
	protected ref array<EntityAI> m_BodyItems;
	protected ref RoomZombies m_RoomZombies;
	protected ref array<EntityAI> m_Canisters;

	override void OnInit()
	{
		super.OnInit();
		m_HelmetPlayers = new array<Man>;
		m_HelmetNear = new array<EntityAI>;
		m_Bodies = new array<EntityAI>;
		m_BodyTimes = new array<int>;
		m_BodyItems = new array<EntityAI>;
		m_RoomZombies = new RoomZombies;
		m_Canisters = new array<EntityAI>;

		// No weather on the moon: values are locked in cfgweather.xml, this stops the map's weather script changing them
		Weather weather = GetGame().GetWeather();
		weather.MissionWeather(true);
		weather.SetDynVolFogDistanceDensity(0);
		weather.SetDynVolFogHeightDensity(0);

		m_MoonSpawns = new array<vector>;
		m_MoonSpawns.Insert("1720.0 0 8972.0"); // Baseline
		m_MoonSpawns.Insert("1336.0 0 8347.0"); // Depot 6
		m_MoonSpawns.Insert("1938.0 0 7901.0"); // Datum
		m_MoonSpawns.Insert("3094.0 0 7372.0"); // Grand Exchange
		m_MoonSpawns.Insert("3937.0 0 7398.0"); // Deep Vein
		m_MoonSpawns.Insert("4999.0 0 7463.0"); // The Spine
		m_MoonSpawns.Insert("6103.0 0 7079.0"); // Pioneer's Gate
		m_MoonSpawns.Insert("4150.0 0 6886.0"); // Undercroft
		m_MoonSpawns.Insert("4775.0 0 6755.0"); // Anchor
		m_MoonSpawns.Insert("5084.0 0 6563.0"); // Sentry
		m_MoonSpawns.Insert("1346.0 0 6553.0"); // Ballast
		m_MoonSpawns.Insert("2637.0 0 6408.0"); // Silent Witness
		m_MoonSpawns.Insert("3443.0 0 6153.0"); // Waystation
		m_MoonSpawns.Insert("4434.0 0 6134.0"); // The Crossing
		m_MoonSpawns.Insert("5219.0 0 5822.0"); // The Narrows
		m_MoonSpawns.Insert("2382.0 0 5533.0"); // The Drop
		m_MoonSpawns.Insert("3470.0 0 5331.0"); // Vanishing Point
		m_MoonSpawns.Insert("4722.0 0 5535.0"); // Last Light
		m_MoonSpawns.Insert("1123.0 0 5420.0"); // First Light
		m_MoonSpawns.Insert("1829.0 0 4989.0"); // Annex B
		m_MoonSpawns.Insert("4601.0 0 5094.0"); // Surveyor
		m_MoonSpawns.Insert("5723.0 0 5425.0"); // Stasis
		m_MoonSpawns.Insert("5328.0 0 5142.0"); // Blind Fall
		m_MoonSpawns.Insert("2903.0 0 4640.0"); // Prospect's Drift
		m_MoonSpawns.Insert("4070.0 0 4655.0"); // Threshold
		m_MoonSpawns.Insert("2122.0 0 3976.0"); // Antigone
	}

	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);
		m_RoomZombies.HoldDown();

		m_HelmetTimer = m_HelmetTimer + timeslice;
		if (m_HelmetTimer < 2)
			return;
		m_HelmetTimer = 0;
		StickHelmets();
		m_RoomZombies.Tick(m_HelmetPlayers);
	}

	// Zombies wear a broken helmet that can't be taken off, and their oxygen is never full. Only needed close to a player, and dead zombies count too
	protected void StickHelmets()
	{
		// forget bodies and canisters that are gone
		for (int i = m_Bodies.Count() - 1; i >= 0; i--)
		{
			if (m_Bodies[i])
				continue;
			m_Bodies.Remove(i);
			m_BodyTimes.Remove(i);
		}
		for (int c = m_Canisters.Count() - 1; c >= 0; c--)
		{
			if (!m_Canisters[c])
				m_Canisters.Remove(c);
		}

		vector reach = Vector(50, 50, 50);
		m_HelmetPlayers.Clear();
		GetGame().GetPlayers(m_HelmetPlayers);
		foreach (Man man : m_HelmetPlayers)
		{
			if (!man)
				continue;
			vector pos = man.GetPosition();
			m_HelmetNear.Clear();
			DayZPlayerUtils.SceneGetEntitiesInBox(pos - reach, pos + reach, m_HelmetNear, QueryFlags.DYNAMIC);
			foreach (EntityAI ent : m_HelmetNear)
			{
				if (!ent || !ent.IsZombie())
					continue;
				StickHelmet(ent);
				if (!ent.IsAlive())
					DrainCanisters(ent);
			}
		}
	}

	protected void StickHelmet(EntityAI zombie)
	{
		ItemBase helmet = ItemBase.Cast(zombie.FindAttachmentBySlotName("Headgear"));
		if (!helmet || !helmet.IsKindOf("zmb_helmet"))
			return;
		if (!helmet.IsRuined())
			helmet.SetHealth01("", "", 0);
		if (helmet.IsLockedInSlot())
			return;
		helmet.LockToParent();
		DrainPack(zombie); // the lock marks zombies that are done, so each pack is only set once
	}

	protected void DrainPack(EntityAI zombie)
	{
		ItemBase pack = ItemBase.Cast(zombie.FindAttachmentBySlotName("Back"));
		if (pack && pack.IsKindOf("bag_emsp"))
			SetLowAir(pack);
	}

	// The game fills a zombie's pockets within a second of its death, with canisters like the ones lying around. A zombie's own hold less.
	// A body is only checked for 5 seconds from when it is first found near a player: a canister a player puts in later keeps its air
	protected void DrainCanisters(EntityAI body)
	{
		int now = GetGame().GetTime();
		int k = m_Bodies.Find(body);
		if (k < 0)
		{
			m_Bodies.Insert(body);
			m_BodyTimes.Insert(now);
		}
		else if (now - m_BodyTimes[k] > 5000)
			return;

		m_BodyItems.Clear();
		body.GetInventory().EnumerateInventory(InventoryTraversalType.PREORDER, m_BodyItems);
		foreach (EntityAI item : m_BodyItems)
		{
			ItemBase tank = ItemBase.Cast(item);
			if (!tank || !tank.IsKindOf("o2_cart") || m_Canisters.Find(tank) >= 0)
				continue;
			SetLowAir(tank);
			m_Canisters.Insert(tank); // each one is only set once
		}
	}

	// A third are empty, the rest hold 5 to 50 percent: 1 to 10 minutes in a pack, half a minute to 5 minutes in a canister
	protected void SetLowAir(ItemBase tank)
	{
		float air = 0;
		if (Math.RandomInt(0, 3) > 0)
			air = Math.Round(tank.GetQuantityMax() * Math.RandomFloat(0.05, 0.5));
		tank.SetQuantity(air, false); // false: an empty one is never deleted
	}

	override void OnMissionStart()
	{
		super.OnMissionStart();

		// start_moon.bat waits for this file before it launches the client
		FileHandle f = OpenFile("$profile:moon_ready.txt", FileMode.WRITE);
		if (f)
		{
			FPrintln(f, "ready");
			CloseFile(f);
		}
	}

	override PlayerBase CreateCharacter(PlayerIdentity identity, vector pos, ParamsReadContext ctx, string characterName)
	{
		vector spawn = m_MoonSpawns.GetRandomElement();
		spawn[1] = GetGame().SurfaceY(spawn[0], spawn[2]);

		Entity playerEnt = GetGame().CreatePlayer(identity, characterName, spawn, 0, "NONE");
		Class.CastTo(m_player, playerEnt);
		GetGame().SelectPlayer(identity, m_player);
		return m_player;
	}

	// Without a full sealed suit (helmet, suit, pack with O2, boots, gloves) the mod's life support kills the player
	override void StartingEquipSetup(PlayerBase player, bool clothesChosen)
	{
		player.RemoveAllItems();

		array<string> worn = {"moon_evaboots_black", "moon_workgloves", "spacesuit_pathfinder_gold", "helmet_default", "Moon_UKAssVest"};
		foreach (string wornType : worn)
		{
			if (!player.GetInventory().CreateAttachment(wornType))
				Print("[MoonKit] could not wear " + wornType);
		}

		EntityAI pack = player.GetInventory().CreateAttachment("bag_emsp");
		if (!pack)
		{
			Print("[MoonKit] could not wear bag_emsp");
			return;
		}
		FillItem(pack);

		// Exactly fills the pack's 6x4 space, so keep the big items first
		array<string> packed = {"o2_cart", "o2_cart", "nutrient_gel_pack", "hydration_pack", "breach_dressing", "heatpacket_custom"};
		foreach (string packedType : packed)
		{
			EntityAI packedItem = pack.GetInventory().CreateEntityInCargo(packedType);
			if (packedItem)
				FillItem(packedItem);
			else
				Print("[MoonKit] no room for " + packedType);
		}
	}

	protected void FillItem(EntityAI entity)
	{
		ItemBase item = ItemBase.Cast(entity);
		if (item && item.HasQuantity())
			item.SetQuantityMax();
	}
};

Mission CreateCustomMission(string path)
{
	return new CustomMission();
}
