# Run from the repository root with UCRT64 GCC, Git and CMake on PATH.
param([int[]]$Rows = @(100, 1000, 3000), [int]$Repeats = 3)
$ErrorActionPreference = "Stop"
function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed ($LASTEXITCODE)" }
}

$dir = "build-validation/comparison-" + [guid]::NewGuid()
New-Item -ItemType Directory -Path $dir | Out-Null
$old = "$dir/mdb2"
Invoke-Checked git @("archive", "bd0ea8f", "-o", "$dir/source.zip")
Expand-Archive "$dir/source.zip" $old
$flags = @("-std=c++23", "-O3", "-DNDEBUG", "-fexec-charset=ASCII")
foreach ($version in "MDB2", "MDB3") {
    $src = if ($version -eq "MDB2") { $old } else { "." }
    $options = $flags + @("-I", "$src/include", "benchmarks/storage.cpp")
    if ($version -eq "MDB2") { $options += "-DMINIDB_MDB2" }
    foreach ($unit in "database", "bplus_tree", "parser", "tokenizer") {
        $options += "$src/src/$unit.cpp"
    }
    Invoke-Checked g++ ($options + @("-lpsapi", "-o", "$dir/$version.exe"))
}

"version,trial,rows,indexes,private_mib,insert_ms,bytes,load_ms"
foreach ($n in $Rows) {
    foreach ($indexes in 0, 1) {
        for ($trial = 1; $trial -le $Repeats; $trial++) {
            $order = @("MDB2", "MDB3")
            if ($trial % 2 -eq 0) { [array]::Reverse($order) }
            foreach ($version in $order) {
                $line = Invoke-Checked "$dir/$version.exe" @("$n", "$indexes")
                "$version,$trial," + (($line.Split(","))[0..5] -join ",")
            }
        }
    }
}
