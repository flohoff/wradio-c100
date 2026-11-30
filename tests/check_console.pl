#!/usr/bin/perl
# Fails if code below the given directory writes to the console directly
use strict;
use warnings;
use File::Find;

my @found;
find(
    {
        no_chdir => 1,
        wanted   => sub {
            return unless /\.(c|cpp|h|hpp)$/;
            open my $fh, "<", $_ or die "$_: $!";
            my $code = do { local $/; <$fh> };
            # blank comments and strings, keeping the line numbers
            $code =~ s{(//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')}
                      {my $m = $1; $m =~ s/[^\n]//g; $m}ges;
            my ($line, @skip) = (0);
            for (split /\n/, $code, -1) {
                $line++;
                if (/^\s*#\s*if(?:def|ndef)?\b\s*(\S*)/) {
                    push @skip, $1 eq "0" || @skip && $skip[-1];
                }
                elsif (/^\s*#\s*(?:else|elif)\b/) {
                    $skip[-1] = @skip > 1 && $skip[-2] if @skip;
                }
                elsif (/^\s*#\s*endif\b/) { pop @skip }
                elsif (!(@skip && $skip[-1])
                    && /\bstd::(?:cout|cerr|clog)\b|\b(?:printf|puts|perror)\s*\(|\bf(?:printf|puts)\s*\(\s*std(?:out|err)\b/)
                {
                    push @found, "$File::Find::name:$line: $_";
                }
            }
        },
    },
    @ARGV
);
print "$_\n" for @found;
exit(@found ? 1 : 0);
