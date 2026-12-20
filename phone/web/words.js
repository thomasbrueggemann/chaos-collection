const iOS = /iPad|iPhone|iPod/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
export const WORDS = {
  tap: 'Tap the green button!', allow: 'Tap "Allow"!', allowWhy: 'So the characters can hear you.\nThe microphone is only on during a call.',
  nomic: 'I can’t hear you!', again: 'Try again', noTalk: 'Tap pictures instead',
  micHow: iOS ? 'Tap the button left of the address, then\nWebsite Settings > Microphone > Allow.' : 'Tap the sign left of the address, then\nPermissions > Microphone > Allow.',
  setupTitle: 'Waking them up', ready: 'Ready!', testRing: 'Test ring! Pick up!', louder: 'Can’t hear it? Turn the volume up!',
  calling: 'is calling you!', news: 'Chaos News', seeking: 'Looking for the game…', missed: 'Too late!',
  noNews: 'Let’s see what happens…', shrug: 'They will think of something.', ended: 'Bye!', lostCall: 'The line broke!',
  hint: 'Leave this page open, or I can’t ring!', hintMissed: 'A call came while I was asleep. Leave me open!',
  gone: 'The game is closed. Bye!', goneSmall: 'Scan the code again next time.', expired: 'This code is old. Scan the new one!', expiredSmall: 'In the game: PHONE',
  busy: 'Another phone has the line!', busySmall: 'Close the page there, then I take over.', old: 'This browser is too old for me.',
  trouble: 'Oh no, something got stuck.', disk: 'The computer is too full! It needs more free space.', net: 'The computer needs the internet once.',
  listening: 'Listening…',
  snapOpen: 'Take the photo!', snapAim: 'Point me at ONE picture on the TV!', snapGot: 'Got it! Snap!', snapNone: 'Closer! I only see fluff.', snapNo: 'No camera? Tap a picture or say it!',
  jokes: ['Teaching the neighbours how to hold a phone…', 'Untangling the curly phone cord…', 'Gus bit through the cable. New cable…', 'Feeding Gary a cookie…',
  'Wiping banana off the buttons…', 'Grandma is looking for her other glasses…', 'Counting the raccoons… again…', 'Barb is warming up her voice. LA LA LA!',
  'Asking the goose to be quiet. She said no.', 'Sir Reeks forgot how phones work…', 'Smelling the speaker. Smells fine…', 'Dave is dancing on the telephone pole…'],
  toys: { fart: ['PFFRRT!', 'Oops!', 'BRAAAP!'], honk: ['HONK!', 'HO-HONK!'], boing: ['BOING!', 'DOINGGG!'], burp: ['BURP!', 'Excuse me!'], splat: ['SPLORCH!', 'SPLAT!'], bell: ['RING!'] },
};
