# Fixed, synthetic pause points. Each | marks the caret before an intended
# word ending. Other completions may be grammatical but do not count as exact.
[CmdletBinding()]
param(
    [string]$Probe = (Join-Path $PSScriptRoot '..\build\ShiftlessProbe.exe'),
    [switch]$Early
)
$ErrorActionPreference = 'Stop'
$cases = @(
    'The package was delivered yeste|rday'
    'Could we set up a meet|ing'
    'Please read the instruc|tions'
    'We have a few more ques|tions'
    "I'll be ready in five minu|tes"
    'I made a small mist|ake'
    'Please accept our apolog|ies'
    'Where is the nearest restau|rant'
    'What a beautiful morn|ing'
    'Can you send me a pict|ure'
    'The weather is getting cold|er'
    'We need to make a deci|sion'
    'Can I ask you a ques|tion'
    'I am waiting for your resp|onse'
    'We found a simple solu|tion'
    'He works at the local libr|ary'
    'Our flight has been canc|elled'
    'Please let me know what you thin|k'
    'The price includes free ship|ping'
    'I have a dentist appoi|ntment'
    'Have you finished your homew|ork'
    'She bought a new lapto|p'
    'Would you like some coff|ee'
    'This is very impo|rtant'
    'Let us know if you need assis|tance'
    'I hope you feel bett|er'
    'I have never been to this coun|try'
    'We are going to the airp|ort'
    'I left my keys in the kitc|hen'
    'The bus arrives every ten minu|tes'
    'What time does the store clos|e'
    'I enjoyed reading your arti|cle'
    'We are almost fini|shed'
    'Are you free this afte|rnoon'
    'I would like to make a reser|vation'
    'I forgot to bring my umbre|lla'
    'We are happy to anno|unce'
    'We are looking for a new apart|ment'
    'Please find the details bel|ow'
    'They are playing foot|ball'
)
if ($Early) {
    # Reuse the same sentences with the pause after the third letter.
    $cases = @($cases | ForEach-Object { $_ -replace ' ([a-z]{3})([a-z]*)\|', ' $1|$2' })
}
$prefixes = @($cases | ForEach-Object { $_.Split('|')[0] })
$rows = @(& $Probe --suggest @prefixes)
if ($LASTEXITCODE -or $rows.Count -ne $cases.Count) {
    throw 'Expected one response per input from the LLM edition of ShiftlessProbe with --suggest.'
}
$exact = 0
$offered = 0
$saved = 0
$times = @()
for ($i=0; $i -lt $cases.Count; ++$i) {
    $row = $rows[$i]
    if (!$row.StartsWith($prefixes[$i]) -or $row -notmatch '  ([0-9.]+) ms$') {
        throw "Unexpected probe output for $($prefixes[$i])"
    }
    $ms = [double]::Parse($Matches[1],[Globalization.CultureInfo]::InvariantCulture)
    if ($row -match '  "([^"]+)"  [0-9.]+ ms$') {
        $actual = $Matches[1]
        ++$offered
        $times += $ms
        if ($actual -ceq $cases[$i].Split('|')[1]) {
            ++$exact
            $saved += $actual.Length - 1 # one Tab to accept
            continue
        }
        Write-Output "Other ending    $($cases[$i])    offered '$actual'"
    } else {
        Write-Output "No completion   $($cases[$i])"
    }
}
Write-Output "$exact/$($cases.Count) exact endings, $offered completions offered, $saved potential keystrokes saved including Tab."
if ($times.Count) {
    $times = @($times | Sort-Object)
    $middle = ($times.Count - 1) / 2
    $median = ($times[[math]::Floor($middle)] + $times[[math]::Ceiling($middle)]) / 2
    Write-Output ("Median wait for displayed completions {0:F2} ms." -f $median)
}

# Count any inline extension on phrases intentionally complete at the caret.
# A reading candidate is a separate feature and does not count as a suffix.
$finished = @(
    'We are on the same page'
    'Please come to the meeting'
    'Can you tell me your name'
    'The weather is nice today'
    'We are all doing fine'
    'I forgot to bring my umbrella'
    'I went to the store'
    'It was a very good idea'
    'I have some time'
    'I want to go home'
    'My name is Chris'
    'We are doing well'
    'What is your phone number'
    'Please let me know'
    'I am back at work'
    'Here is the report'
    'I believe you are right'
    'It took a long time'
    'It is a difficult problem'
    'I am completely sure'
    'This looks like a mistake'
    'She works at the school'
    'Thank you very much'
    'I have read the book'
    'We can discuss the details'
    'I am about to leave'
    'Have a good night'
    'Please take a seat'
    'Please take a look'
    'Do you need any help'
    'I hope you feel better'
    'I like your offer'
    'The price has gone up'
    'This is the latest news'
    'The game ends here'
    'Can you explain this'
    'I do not know yet'
    'I can do this myself'
    'I sent you a message'
    'The meeting has been postponed'
    'I love my dog'
    'Please send the report today'
    'The deadline is next week'
    'I wish you all the best'
    'What is the best option'
    'My friend lives in town'
    'I went for a walk'
    'How do you like the city'
    'Please take your time'
    'That''s a good point'
)
if ($Early) {
    # Include everyday three-letter words and abbreviations that could
    # start longer English words. These phrases are complete at the caret.
    $finished = @(
        'The answer is yes'
        'How are you'
        'I think you can'
        'I am here now'
        'I am going out'
        'I know how'
        'Do you want one'
        'I want to try'
        'Can you send me a pic'
        'I like that app'
        'The gallery has new art'
        'I enjoy modern art'
        'The cat is on the mat'
        'I need a new job'
        'I have to run'
        'The day was hot'
        'I found the key'
        'This is my new car'
        'Are you all set'
        'Do you know her'
        'We discussed the law'
        'I have a new dog'
        'You have a good eye'
        'We have a long way'
        'I live near the sea'
        'He lost his leg'
        'She wears a red hat'
        'The day has come to an end'
        'We need some air'
        'I think it was fun'
        'This is not bad'
        'I put it in the bag'
        'I could use a pen'
        'I looked at the map'
        'I cannot see the sun'
        'This is what I did'
        'Where do we get off'
        'I think so too'
        'Can I get a cup'
        'I know you are'
        'I just bought a new fan'
        'It is a small box'
        'Please go to bed'
        'I can see the sky'
        'I am waiting for the bus'
        'Hold on a sec'
        'I am not a pro'
        'The door is red'
        'What are we looking for'
        'The car is new'
    )
}
$rows = @(& $Probe --suggest @finished)
if ($LASTEXITCODE -or $rows.Count -ne $finished.Count) {
    throw 'Expected one response per finished phrase.'
}
$extras = 0
for ($i=0; $i -lt $finished.Count; ++$i) {
    if (!$rows[$i].StartsWith($finished[$i])) { throw 'Unexpected order in the finished phrase replay.' }
    if ($rows[$i] -match '  "([^"]+)"  [0-9.]+ ms$') {
        ++$extras
        Write-Output "Extension       $($finished[$i])    offered '$($Matches[1])'"
    }
}
Write-Output "$extras/$($finished.Count) finished phrases received an inline extension."
