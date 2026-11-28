$root = 'E:\GitRepos\VamlPOC'
$m = @{}
$files = Get-ChildItem -Path $root -Recurse -Include *.cpp,*.h,*.hpp -File |
    Where-Object { $_.FullName -notmatch '\\(build|build_out|x64|\.git|CMakeFiles|third_party|_deps)\\' }
foreach ($f in $files) {
    foreach ($l in [System.IO.File]::ReadAllLines($f.FullName)) {
        $x = [regex]::Match($l, '#\s*include\s*[<"]([^>"]+)[>"]')
        if ($x.Success) {
            $k = $x.Groups[1].Value
            if ($k -notmatch '^vaml/') {
                if ($m.ContainsKey($k)) { $m[$k]++ } else { $m[$k] = 1 }
            }
        }
    }
}
Write-Output '=== NON-VAML (system / third-party) INCLUDE FREQUENCY, top 30 ==='
$m.GetEnumerator() | Sort-Object Value -Descending | Select-Object -First 30 | ForEach-Object {
    Write-Output ('{0,5}  {1}' -f $_.Value, $_.Key)
}
