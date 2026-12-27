#include "check.h"
#include "online/live_log.h"

using namespace sf3tsoereborn::online;
using Lines = std::vector<std::string>;

int main() {
  const uint32_t args[] = {0xFB, 0x000B0010, 0x1C};
  CHECK(FormatCall("XMsgInProcessCall", args, 0) == "XMsgInProcessCall 0xfb 0xb0010 0x1c -> 0x0");
  CHECK(FormatCall("NetDll_socket", {}, 0xFFFFFFFF) == "NetDll_socket -> 0xffffffff");

  CHECK(XgiMessageName(0x000B0010) == "XSessionCreate");
  CHECK(XgiMessageName(0x000B0016) == "XSessionSearch");
  CHECK(XgiMessageName(0x000BFFFF) == "");

  const uint8_t bytes[] = {0x82, 0x01, 0x00, 0x10, 0, 0, 0, 5, 9};  // the odd byte at the end is not shown
  CHECK(DescribeMessage(0xFB, 0x000B0010, bytes) == " XSessionCreate [82010010 00000005]");
  CHECK(DescribeMessage(0xFB, 0x000BFFFF, {}) == " message 0xbffff []");
  CHECK(DescribeMessage(0xFC, 0x000B0010, {}) == " message 0xb0010 []");  // the names belong to 0xFB only
  const std::vector<uint8_t> big(400, 0);
  CHECK(DescribeMessage(0xFB, 0x000B0010, big).ends_with(" ...]"));

  // Two calls taking turns every frame are each written once, not every frame.
  CallFolder folder(100);
  CHECK(folder.Add("a", "a -> 1") == Lines{"a -> 1"});
  CHECK(folder.Add("b", "b -> 1") == Lines{"b -> 1"});
  for (int i = 0; i < 1000; ++i) {
    CHECK(folder.Add("a", "a -> 1").empty());
    CHECK(folder.Add("b", "b -> 1").empty());
  }
  CHECK(folder.Add("a", "a -> 2") == Lines({"  (a: last answer given 1001 times)", "a -> 2"}));
  CHECK(folder.Flush() == Lines{"  (b: last answer given 1001 times)"});
  CHECK(folder.Flush().empty());

  CallFolder small(2);
  CHECK(small.Add("a", "1").size() == 1);
  CHECK(small.Add("a", "2").size() == 1);
  CHECK(small.Add("a", "3") == Lines{"log limit reached"});
  CHECK(small.Add("a", "4").empty());
  CHECK(small.Flush().empty());

  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
