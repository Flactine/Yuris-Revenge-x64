# SPDX-License-Identifier: GPL-3.0-or-later
import unittest

from campaign_refs import convert, registry
from check_campaign import audit


class CampaignReferences(unittest.TestCase):
    def test_every_asset_round_trip(self):
        for profile, totals in (("RA2", (510, 137, 10, 7, 305, 57, 45, 9)),
                                ("YR", (620, 204, 10, 12, 402, 82, 65, 12))):
            groups = registry(profile)
            self.assertEqual(tuple(len(pair[0]) for pair in groups.values()), totals)
            rows = [f"[Basic]\nReferenceProfile={profile}\n[Actions]\n"]
            for op, kind in ((41, "Anim"), (42, "Weapon"), (43, "VoxelAnim"), (129, "SuperWeapon")):
                for i in range(len(groups[kind][0])):
                    rows.append(f"T{op}_{i}=1,{op},{11 if op == 129 else 0},{i},0,0,0,0,A\n")
            rows.append("[Events]\n")
            for op, kind in ((19, "Building"), (20, "Unit"), (21, "Infantry"), (22, "Aircraft")):
                for i in range(len(groups[kind][0])):
                    rows.append(f"E{op}_{i}=1,{op},0,{i}\n")
            raw = "".join(rows).encode()
            named, changed = convert(raw, profile)
            self.assertEqual(changed, sum(totals))
            self.assertEqual(convert(named, profile, True), (raw, changed))

    def test_preserve_other_fields_and_bytes(self):
        raw = (b"\xef\xbb\xbf[Basic]\r\n; \xd6\xd0\xce\xc4\r\n[Actions]\r\n"
               b"T=2,14,0,8,0,0,0,0,A,41,0, 479 ,0,0,0,0,B ; keep\r\n"
               b"[S]\r\n0=51,197087\r\n[Other]\r\n0=51,479\r\n"
               b"[ScriptTypes]\r\n1=S\r\n[Digest]\r\n1=stale\r\n")
        named, count = convert(raw, "RA2")
        self.assertEqual(count, 2)
        self.assertIn(b" @Anim:ARRWSE ", named)
        self.assertIn(b"@Anim:ARRWSE|3", named)
        self.assertEqual(convert(named, "RA2", True)[0],
                         raw.replace(b"[Basic]\r\n", b"[Basic]\r\nReferenceProfile=RA2\r\n")
                         .replace(b"1=stale\r\n", b""))

    def test_same_index_different_source(self):
        data = b"[Basic]\n[Actions]\nT=1,42,0,13,0,0,0,0,B"
        self.assertIn(b"@Weapon:FlakWeapon", convert(data, "RA2")[0])
        self.assertIn(b"@Weapon:OilExplosion", convert(data, "YR")[0])

    def test_map_slots_and_packed_targets(self):
        data = (b"[Basic]\nReferenceProfile=YR\n[BuildingTypes]\n5=GAPOWR\n0=Annex\n2=annex\n"
                b"[Events]\nT=4,32,0,402,60,2,4,MTNK,57,0,402,54,0,0\n"
                b"[ScriptTypes]\n0=S\n[S]\n" +
                "".join(f"{n}={op},{402 + (n << 16)}\n" for n, op in enumerate((46, 47, 56, 58))).encode())
        named, count = convert(data, "YR")
        self.assertEqual(count, 7)
        self.assertIn(b"60,2,4,MTNK,57,0,@Building:Annex,54,0,@Infantry:E1", named)
        self.assertIn(b"3=58,@Building:Annex|3", named)
        self.assertEqual(convert(named, "YR", True), (data, count))
        for bad in (b"403", b"262546", b"@Building:Annex|4", b"@Building:", b"@Unit:Annex"):
            with self.assertRaises(ValueError):
                convert(data.replace(b"46,402", b"46," + bad), "YR")

    def test_audit_raw_ids_and_global_links(self):
        data = (b"[Basic]\n[Houses]\n0=Base\n[Base]\nCountry=Americans\n"
                b"[Units]\n0=Base,MTNK,256,3,4\n[TeamTypes]\n1=Team\n[Team]\n"
                b"House=Base\nTaskForce=Global\nScript=Missing\n"
                b"[Triggers]\nT=Base,<none>,Check\n[Events]\nT=1,20,0,9\n")
        result = audit(data, "YR", rules=[b"[VehicleTypes]\n1=MyTank\n"],
                       compat=b"[YR.Units]\nMTNK=MyTank\n", ai=[b"[TaskForces]\n0=Global\n"])
        self.assertEqual([line for line, _ in result], [7, 13])
        self.assertIn("MTNK", result[0][1])
        self.assertIn("Missing", result[1][1])

    def test_audit_ambiguous_house_bad_indices_and_links(self):
        data = (b"[Basic]\n[Houses]\n0=One\n1=Two\n[One]\nCountry=French\n[Two]\nCountry=French\n"
                b"[Triggers]\nTest=French,Lost,Example\n[Events]\nTest=2,19,0,999,20,0,@Unit:MTNK\n"
                b"[Actions]\nTest=1,80,1,MissingTeam,0,0,0,0,A\n[TaskForces]\n0=Squad\n[Squad]\n0=2,LostUnit\n")
        self.assertEqual([n for n, _ in audit(data, "YR")], [10, 10, 12, 14, 18])
        self.assertEqual([n for n, _ in audit(data, "YR", compat=b"[YR.Houses]\nFrench=One\n"
                                              b"[YR.Buildings]\n999=GAPOWR\n")], [10, 14, 18])

    def test_audit_uses_map_declarations_and_split_target_lists(self):
        data = (b"[Basic]\n[BuildingTypes]\n0=Annex\n[Triggers]\nTest=<none>,<none>,Example\n"
                b"[Events]\nTest=3,32,0,402,20,0,9,21,0,@Infantry:E1\n"
                b"[ScriptTypes]\n0=S\n[S]\n0=46,@Building:Annex|2\n")
        layers = [b"[InfantryTypes]\n1=E1\n", b"[VehicleTypes]\n1=MTNK\n"]
        self.assertFalse(audit(data, "YR", rules=layers))
        self.assertEqual(len(audit(data, "YR", rules=layers[:1])), 1)
        self.assertEqual(len(audit(data.replace(b"|2", b"|5"), "YR")), 1)

    def test_reject_ambiguous_or_invalid_input(self):
        for data in (b"[Basic]\nReferenceProfile=RA2", b"[Basic]\n[Actions]\nx=2,41,0,23",
                     b"[Basic]\n[Actions]\nx=1,41,0,999,0,0,0,0,A",
                     b"[Basic]\n[Actions]\nx=1,42,0,@Anim:WAKE2,0,0,0,0,A"):
            with self.assertRaises(ValueError):
                convert(data, "YR")
        with self.assertRaises(ValueError):
            convert(b"[Basic]\n[Actions]\nx=1,42,0,@Weapon:Custom,0,0,0,0,A", "YR", True)


if __name__ == "__main__":
    unittest.main()
