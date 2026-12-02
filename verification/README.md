# Focused regression
Run against local source with overlay installed. The fixture extractor requires your own UAC Ultra WAD; it is not included. The C++ test uses real policy, artwork masks, merge helper and bake transport, not the complete renderer.
```
python verification/extract_fixtures.py /path/to/uacultra.wad /tmp/hf_fixtures
c++ -std=c++17 -O2 -I/path/to/duct-tape-doom-main/platform verification/ceiling_transport_test.cpp -o /tmp/hf_ceiling_test
/tmp/hf_ceiling_test /tmp/hf_fixtures
```
See results.txt. White RGB synthetic test; full game not tested.
