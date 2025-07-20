/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * Copyright (c) 2008 INRIA
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 * Author: Mathieu Lacage <mathieu.lacage@sophia.inria.fr>
 */
#include "enqueue-ts-tag.h"

namespace ns3 {

NS_OBJECT_ENSURE_REGISTERED (EnqueueTSTag);

TypeId 
EnqueueTSTag::GetTypeId (void)
{
  static TypeId tid = TypeId ("ns3::EnqueueTSTag")
    .SetParent<Tag> ()
    .AddConstructor<EnqueueTSTag> ()
  ;
  return tid;
}
TypeId 
EnqueueTSTag::GetInstanceTypeId (void) const
{
  return GetTypeId ();
}
uint32_t 
EnqueueTSTag::GetSerializedSize (void) const
{
  return 4;
}
void 
EnqueueTSTag::Serialize (TagBuffer buf) const
{
  buf.WriteU32 (m_timeStamp);
}
void 
EnqueueTSTag::Deserialize (TagBuffer buf)
{
  m_timeStamp = buf.ReadU32 ();
}
void 
EnqueueTSTag::Print (std::ostream &os) const
{
  os << "EnqueueTimeStamp=" << m_timeStamp;
}
EnqueueTSTag::EnqueueTSTag ()
  : Tag () 
{
}

EnqueueTSTag::EnqueueTSTag (uint32_t ts)
  : Tag (),
  m_timeStamp (ts)
{
}

void
EnqueueTSTag::SetEnqueueTSTag (uint32_t ts)
{
  m_timeStamp = ts;
}
uint32_t
EnqueueTSTag::GetEnqueueTSTag (void) const
{
  return m_timeStamp;
}

} // namespace ns3

