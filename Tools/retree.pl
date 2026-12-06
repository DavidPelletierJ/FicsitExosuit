# Rewrites each research row of GetResearchDefs: puts its tree first, and sets its coordinates and parents.
# Usage: perl -0pi retree.pl FPAResearch.cpp
# Grid: odd columns sit half a row higher; s = 2*row (even column) or 2*row-1 (odd). Each tree: one root,
# then every module in its own column, one Mk per row. Checks cells are unique and parents sit higher.
my %map = (
  # Power: root PowerCell1 at the top; each column is one module, Mk by Mk down the rows
  PowerCell1 => [q(Power), 3, 0, q()],
  PowerCell2 => [q(Power), 0, 2, q(PowerCell1)],
  PowerCell3 => [q(Power), 0, 3, q(PowerCell2)],
  PowerCell4 => [q(Power), 0, 4, q(PowerCell3)],
  Charger1 => [q(Power), 2, 1, q(PowerCell1)],
  Charger2 => [q(Power), 2, 2, q(Charger1)],
  Charger3 => [q(Power), 2, 3, q(Charger2)],
  Charger4 => [q(Power), 2, 4, q(Charger3)],
  DenseCells => [q(Power), 4, 1, q(PowerCell1)],
  Battery3 => [q(Power), 4, 2, q(DenseCells)],
  Battery4 => [q(Power), 4, 3, q(Battery3)],
  Battery5 => [q(Power), 4, 4, q(Battery4)],
  CapacitorCoils => [q(Power), 6, 2, q(PowerCell1)],
  Capacitor3 => [q(Power), 6, 3, q(CapacitorCoils)],
  Capacitor4 => [q(Power), 6, 4, q(Capacitor3)],
  Capacitor5 => [q(Power), 6, 5, q(Capacitor4)],
  GeneratorTuning => [q(Power), 1, 2, q(PowerCell1)],
  Generator3 => [q(Power), 1, 3, q(GeneratorTuning)],
  Generator4 => [q(Power), 1, 4, q(Generator3)],
  Generator5 => [q(Power), 1, 5, q(Generator4)],
  Expansion1 => [q(Power), 3, 2, q(PowerCell1)],
  Expansion2 => [q(Power), 3, 3, q(Expansion1)],
  Expansion3 => [q(Power), 3, 4, q(Expansion2)],
  Expansion4 => [q(Power), 3, 5, q(Expansion3)],
  Efficiency1 => [q(Power), 5, 2, q(PowerCell1)],
  Efficiency2 => [q(Power), 5, 3, q(Efficiency1)],
  Efficiency3 => [q(Power), 5, 4, q(Efficiency2)],
  Efficiency4 => [q(Power), 5, 5, q(Efficiency3)],
  # Movement: root Stride1 at the top; walking on the left, Jump Boosters straight below the root, sprint on the right
  Stride1 => [q(Movement), 3, 0, q()],
  Stride2 => [q(Movement), 0, 2, q(Stride1)],
  Stride3 => [q(Movement), 0, 3, q(Stride2)],
  Stride4 => [q(Movement), 0, 4, q(Stride3)],
  Jump1 => [q(Movement), 3, 1, q(Stride1)],
  Jump2 => [q(Movement), 3, 2, q(Jump1)],
  Jump3 => [q(Movement), 3, 3, q(Jump2)],
  Jump4 => [q(Movement), 3, 4, q(Jump3)],
  Sprint1 => [q(Movement), 6, 2, q(Stride1)],
  Sprint2 => [q(Movement), 6, 3, q(Sprint1)],
  Sprint3 => [q(Movement), 6, 4, q(Sprint2)],
  Sprint4 => [q(Movement), 6, 5, q(Sprint3)],
  # Protection: root ShockAbsorbers at the top; each column is one module, Mk by Mk down the rows
  ShockAbsorbers => [q(Protection), 3, 0, q()],
  Fall3 => [q(Protection), 0, 2, q(ShockAbsorbers)],
  Fall4 => [q(Protection), 0, 3, q(Fall3)],
  Fall5 => [q(Protection), 0, 4, q(Fall4)],
  ShieldEmitters => [q(Protection), 2, 1, q(ShockAbsorbers)],
  Shield3 => [q(Protection), 2, 2, q(ShieldEmitters)],
  Shield4 => [q(Protection), 2, 3, q(Shield3)],
  Shield5 => [q(Protection), 2, 4, q(Shield4)],
  Plating => [q(Protection), 4, 1, q(ShockAbsorbers)],
  Armor3 => [q(Protection), 4, 2, q(Plating)],
  Armor4 => [q(Protection), 4, 3, q(Armor3)],
  Armor5 => [q(Protection), 4, 4, q(Armor4)],
  NanoRepair => [q(Protection), 6, 2, q(ShockAbsorbers)],
  Repair3 => [q(Protection), 6, 3, q(NanoRepair)],
  Repair4 => [q(Protection), 6, 4, q(Repair3)],
  Repair5 => [q(Protection), 6, 5, q(Repair4)],
  # Hazard: root FilterEfficiency at the top; each column is one module, Mk by Mk down the rows
  FilterEfficiency => [q(Hazard), 3, 0, q()],
  Gas3 => [q(Hazard), 2, 1, q(FilterEfficiency)],
  Gas4 => [q(Hazard), 2, 2, q(Gas3)],
  Gas5 => [q(Hazard), 2, 3, q(Gas4)],
  Radiation2 => [q(Hazard), 4, 1, q(FilterEfficiency)],
  Radiation3 => [q(Hazard), 4, 2, q(Radiation2)],
  Radiation4 => [q(Hazard), 4, 3, q(Radiation3)],
  Radiation5 => [q(Hazard), 4, 4, q(Radiation4)],
  # Jetpack: root JetThrust2 at the top; fuel on the left, thrust straight below the root, refill on the right
  JetThrust2 => [q(Jetpack), 3, 0, q()],
  JetThrust3 => [q(Jetpack), 3, 1, q(JetThrust2)],
  JetThrust4 => [q(Jetpack), 3, 2, q(JetThrust3)],
  JetThrust5 => [q(Jetpack), 3, 3, q(JetThrust4)],
  JetFuel2 => [q(Jetpack), 0, 2, q(JetThrust2)],
  JetFuel3 => [q(Jetpack), 0, 3, q(JetFuel2)],
  JetFuel4 => [q(Jetpack), 0, 4, q(JetFuel3)],
  JetFuel5 => [q(Jetpack), 0, 5, q(JetFuel4)],
  JetRefill2 => [q(Jetpack), 6, 2, q(JetThrust2)],
  JetRefill3 => [q(Jetpack), 6, 3, q(JetRefill2)],
  JetRefill4 => [q(Jetpack), 6, 4, q(JetRefill3)],
  JetRefill5 => [q(Jetpack), 6, 5, q(JetRefill4)],
  # Flight: root HoverSpeed2 at the top; energy use on the left, flying speed straight below the root, dash on the right
  HoverSpeed2 => [q(Flight), 3, 0, q()],
  HoverSpeed3 => [q(Flight), 3, 1, q(HoverSpeed2)],
  HoverSpeed4 => [q(Flight), 3, 2, q(HoverSpeed3)],
  HoverSpeed5 => [q(Flight), 3, 3, q(HoverSpeed4)],
  HoverEff2 => [q(Flight), 0, 2, q(HoverSpeed2)],
  HoverEff3 => [q(Flight), 0, 3, q(HoverEff2)],
  HoverEff4 => [q(Flight), 0, 4, q(HoverEff3)],
  HoverEff5 => [q(Flight), 0, 5, q(HoverEff4)],
  Boost2 => [q(Flight), 6, 2, q(HoverSpeed2)],
  Boost3 => [q(Flight), 6, 3, q(Boost2)],
  Boost4 => [q(Flight), 6, 4, q(Boost3)],
  Boost5 => [q(Flight), 6, 5, q(Boost4)],
);

# Check the layout before touching the file: unique cells per tree, and every parent sitting higher.
sub s_of { my ($x, $y) = @_; return $x % 2 ? 2 * $y - 1 : 2 * $y; }
my %seen;
for my $name (sort keys %map) {
  my ($tree, $x, $y, $parents) = @{$map{$name}};
  die "cell $tree $x,$y used twice ($name, $seen{\"$tree $x $y\"})\n" if $seen{"$tree $x $y"};
  $seen{"$tree $x $y"} = $name;
  for my $p (grep { length } split /,/, $parents) {
    my ($pt, $px, $py) = @{$map{$p} or die "unknown parent $p\n"};
    die "$name and parent $p are in different trees\n" if $pt ne $tree;
    die "$name ($x,$y) is not below parent $p ($px,$py)
" unless s_of($x, $y) > s_of($px, $py);
    # Vanilla roads always end with a straight step down into the child: diagonals give one half row per column,
    # so a child in another column must be at least one full row deeper than the diagonals alone reach.
    my $dx = abs($x - $px);
    die "$name ($x,$y) is too close to parent $p ($px,$py) for its road to end straight down\n"
      if $dx && s_of($x, $y) - s_of($px, $py) < $dx + 2;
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
die "rewrote $done rows, expected 88\n" unless $done == 88;
