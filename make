#!/usr/bin/env perl

# preferentially use makepp for builds

use strict;
use warnings;
use File::Which qw(which);

my $Make = which ("makepp") || "/usr/bin/make";

exec "$Make @ARGV";
