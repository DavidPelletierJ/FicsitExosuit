# Rewrites each research row of GetResearchDefs: puts its tree first, and sets its coordinates and parents.
# Usage: perl -0pi retree.pl FPAResearch.cpp
# Grid: odd columns sit half a row higher; s = 2*row (even column) or 2*row-1 (odd). Links only between neighbours:
# same column one row apart, or next column with s one apart. Weakest line at the top, most OP at the bottom, and no
# line has three nodes stacked straight down.
my %map = (
  # Power: Cell < Charger < Battery < Capacitor < Generator < Power Management < Module Racks (taller, 4-node lines)
  PowerCell1 => [q(Power), 3, 0, q()],
  PowerCell2 => [q(Power), 2, 0, q(PowerCell1)],
  PowerCell3 => [q(Power), 2, 1, q(PowerCell2)],
  PowerCell4 => [q(Power), 1, 2, q(PowerCell3)],
  Charger1 => [q(Power), 4, 0, q(PowerCell1)],
  Charger2 => [q(Power), 4, 1, q(Charger1)],
  Charger3 => [q(Power), 5, 2, q(Charger2)],
  Charger4 => [q(Power), 5, 3, q(Charger3)],
  DenseCells => [q(Power), 3, 1, q(PowerCell1)],
  Battery3 => [q(Power), 3, 2, q(DenseCells)],
  Battery4 => [q(Power), 2, 2, q(Battery3)],
  Battery5 => [q(Power), 2, 3, q(Battery4)],
  CapacitorCoils => [q(Power), 4, 2, q(Charger2,Battery3)],
  Capacitor3 => [q(Power), 3, 3, q(CapacitorCoils)],
  Capacitor4 => [q(Power), 3, 4, q(Capacitor3)],
  Capacitor5 => [q(Power), 4, 4, q(Capacitor4)],
  GeneratorTuning => [q(Power), 5, 5, q(Capacitor5)],
  Generator3 => [q(Power), 5, 6, q(GeneratorTuning)],
  Generator4 => [q(Power), 4, 6, q(Generator3)],
  Generator5 => [q(Power), 4, 7, q(Generator4)],
  Efficiency1 => [q(Power), 2, 4, q(Battery5,Capacitor4)],
  Efficiency2 => [q(Power), 2, 5, q(Efficiency1)],
  Efficiency3 => [q(Power), 3, 6, q(Efficiency2)],
  Efficiency4 => [q(Power), 3, 7, q(Efficiency3)],
  Expansion1 => [q(Power), 3, 8, q(Efficiency4,Generator5)],
  Expansion2 => [q(Power), 4, 8, q(Expansion1)],
  Expansion3 => [q(Power), 4, 9, q(Expansion2)],
  Expansion4 => [q(Power), 3, 10, q(Expansion3)],
  # Movement: Walk < Zipline < Jump < Sprint
  Stride1 => ['Movement', 3, 0, ''],
  Stride2 => ['Movement', 2, 0, 'Stride1'],
  Stride3 => ['Movement', 1, 1, 'Stride2'],
  Stride4 => [q(Movement), 1, 2, q(Stride3)],
  Zipline1 => ['Movement', 4, 0, 'Stride1'],
  Zipline2 => ['Movement', 4, 1, 'Zipline1'],
  Zipline3 => ['Movement', 3, 2, 'Zipline2'],
  Zipline4 => [q(Movement), 4, 2, q(Zipline3)],
  Jump1 => ['Movement', 3, 1, 'Stride1'],
  Jump2 => ['Movement', 2, 1, 'Jump1'],
  Jump3 => ['Movement', 2, 2, 'Jump2'],
  Jump4 => [q(Movement), 1, 3, q(Jump3)],
  Sprint1 => ['Movement', 3, 3, 'Jump3,Zipline3'],
  Sprint2 => ['Movement', 4, 3, 'Sprint1'],
  Sprint3 => ['Movement', 3, 4, 'Sprint2'],
  Sprint4 => [q(Movement), 3, 5, q(Sprint3)],
  # Protection: Fall < Shield < Armor < Auto-Repair
  ShockAbsorbers => ['Protection', 3, 0, ''],
  Fall3 => ['Protection', 2, 0, 'ShockAbsorbers'],
  Fall4 => ['Protection', 1, 1, 'Fall3'],
  Fall5 => [q(Protection), 1, 2, q(Fall4)],
  ShieldEmitters => ['Protection', 4, 0, 'ShockAbsorbers'],
  Shield3 => ['Protection', 4, 1, 'ShieldEmitters'],
  Shield4 => ['Protection', 3, 2, 'Shield3'],
  Shield5 => [q(Protection), 4, 2, q(Shield4)],
  Plating => ['Protection', 3, 1, 'ShockAbsorbers'],
  Armor3 => ['Protection', 2, 1, 'Plating'],
  Armor4 => ['Protection', 2, 2, 'Armor3'],
  Armor5 => [q(Protection), 1, 3, q(Armor4)],
  NanoRepair => ['Protection', 3, 3, 'Armor4,Shield4'],
  Repair3 => ['Protection', 4, 3, 'NanoRepair'],
  Repair4 => ['Protection', 3, 4, 'Repair3'],
  Repair5 => [q(Protection), 3, 5, q(Repair4)],
  # Hazard Shielding: Gas, then Radiation branching off Gas Mk.3; Radiation Mk.4 also needs Gas Mk.4
  FilterEfficiency => ['Hazard', 3, 0, ''],
  Gas3 => ['Hazard', 2, 0, 'FilterEfficiency'],
  Gas4 => ['Hazard', 2, 1, 'Gas3'],
  Gas5 => [q(Hazard), 1, 2, q(Gas4)],
  Radiation2 => ['Hazard', 3, 1, 'Gas3'],
  Radiation3 => ['Hazard', 4, 1, 'Radiation2'],
  Radiation4 => ['Hazard', 3, 2, 'Radiation3,Gas4'],
  Radiation5 => [q(Hazard), 2, 2, q(Radiation4,Gas5)],
);

# Check the layout before touching the file: unique cells per tree, and every parent a grid neighbour.
sub s_of { my ($x, $y) = @_; return $x % 2 ? 2 * $y - 1 : 2 * $y; }
my %seen;
for my $name (sort keys %map) {
  my ($tree, $x, $y, $parents) = @{$map{$name}};
  die "cell $tree $x,$y used twice ($name, $seen{\"$tree $x $y\"})\n" if $seen{"$tree $x $y"};
  $seen{"$tree $x $y"} = $name;
  for my $p (grep { length } split /,/, $parents) {
    my ($pt, $px, $py) = @{$map{$p} or die "unknown parent $p\n"};
    die "$name and parent $p are in different trees\n" if $pt ne $tree;
    my $ds = abs(s_of($x, $y) - s_of($px, $py));
    my $ok = ($px == $x && $ds == 2) || (abs($px - $x) == 1 && $ds == 1);
    die "$name ($x,$y) is not next to parent $p ($px,$py)\n" unless $ok;
  }
}

my $done = 0;
s#\{ (?:T::\w+, )?TEXT\("FPAResearch_(\w+)"\)(.*?\n\s*)\{\d+, \d+\}, \{[^}]*\}#
  my ($name, $mid) = ($1, $2);
  my $m = $map{$name} or die "no mapping for $name\n";
  my $parents = join(', ', map { "TEXT(\"FPAResearch_$_\")" } grep { length } split /,/, $m->[3]);
  $done++;
  "{ T::$m->[0], TEXT(\"FPAResearch_$name\")$mid\{$m->[1], $m->[2]}, {$parents}"
#gse;
die "rewrote $done rows, expected 68\n" unless $done == 68;
